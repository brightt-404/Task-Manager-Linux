"""Session controller with in-memory state."""

import collections, queue
from observe import Monitor
import datetime
import os
import subprocess
import threading
import time
from pathlib import Path


def stamp():
    return datetime.datetime.now().astimezone().isoformat(timespec="milliseconds")


def read_text(path):
    try:
        return Path(path).read_text(errors="replace")
    except OSError:
        return ""


def detail(pid, birth, threads=True):
    base = Path("/proc") / str(pid)

    def identity():
        parts = read_text(base / "stat").rpartition(")")[2].split()
        return len(parts) > 19 and parts[19] == birth

    if not identity():
        return {}
    try:
        fd = len(os.listdir(base / "fd"))
    except OSError:
        fd = None
    if not threads:
        return {"fd": fd} if identity() else {}
    tids = []
    try:
        for item in sorted((base / "task").iterdir())[:256]:
            state = read_text(item / "stat").rpartition(")")[2].split()
            if len(state) >= 37:
                tids.append(
                    [item.name, read_text(item / "comm").strip(), state[0], state[36],
                     state[19], int(state[11]) + int(state[12])]
                )
    except OSError:
        pass
    return dict(fd=fd, threads=tids, hz=os.sysconf("SC_CLK_TCK"),
                sampled=time.monotonic()) if identity() else {}


import signal
import heapq
import platform


def parse(lines):
    s = dict(
        at=stamp(),
        cores={},
        psi={},
        vm={},
        net=[],
        disk=[],
        growth={},
        cpu=None,
        ram=None,
    )
    rows = {}
    for line in lines:
        tag, *a = line.split("\t")
        if tag == "TIMING":
            s["_sample_ns"], s["scan_ms"] = int(a[0]), float(a[1])
        if tag == "TIMES":
            s.update(zip(("usr","sys","idle","wait","steal"),map(float,a)))
        if tag == "INTERVAL":
            s["period_ms"], s["elapsed_ms"] = int(a[0]), round(float(a[1]), 1)
        elif tag == "C":
            if a[0] == "cpu":
                s["cpu"] = float(a[1])
            else:
                s["cores"][a[0]] = float(a[1])
        if tag == "M":
            total, avail, swap, free = map(float, a)
            s.update(
                total=total,
                available=avail,
                swap=swap,
                swapUsed=swap - free,
                ram=round(100 * (1 - avail / total), 2),
            )
        if tag == "L":
            s.update(load=float(a[0]), uptime=int(float(a[1])), kernel=a[2])
        if tag == "F":
            s.update(capacity=float(a[0]), free=float(a[1]))
        if tag == "V":
            s["vm"][a[0]] = float(a[1])
        if tag == "S":
            s["psi"][a[0]] = float(a[1])
        if tag == "T":
            s["growth"][a[0]] = list(map(float, a[1:]))
        if tag in ("N", "D"):
            s["net" if tag == "N" else "disk"].append([a[0], *map(float, a[1:])])
        if tag == "P" and len(a) == 11:
            pid, parent, cpu, rss, n, state, start, name, uid, rd, wr = a
            k = pid + "-" + start
            rows[k] = dict(
                key=k,
                pid=int(pid),
                ppid=int(parent),
                name=name,
                cpu=float(cpu),
                rss=float(rss),
                threads=int(n),
                state=state,
                uid=int(uid),
                read=float(rd),
                write=float(wr),
            )
    for metric, source, index in (
        ("rx", "net", 1),
        ("tx", "net", 2),
        ("read", "disk", 1),
        ("write", "disk", 2),
    ):
        s[metric] = round(sum(v[index] for v in s[source]), 3) if s[source] else None
    s["busy"] = max((v[3] for v in s["disk"]), default=None)
    s["errors"] = sum(v[3] + v[4] for v in s["net"])
    s["zombies"] = sum(r["state"] == "Z" for r in rows.values())
    s["threads"] = sum(r["threads"] for r in rows.values())
    s["count"] = len(rows)
    return s, rows


def top(rows, field):
    return heapq.nlargest(
        5, (r for r in rows.values() if r[field] >= 0), key=lambda r: r[field]
    )


class Health:
    """Require three seconds of bad readings and five seconds of recovery."""

    def __init__(self):
        self.bad = collections.Counter()
        self.good = collections.Counter()
        self.active = {}
        self.ema = {}

    def assess(self, s, rows):
        alerts = {}

        def add(code, title, evidence, plan, field=None, key=None):
            if not key and field:
                candidates = top(rows, field)
                if candidates and candidates[0][field] > 0:
                    key = candidates[0]["key"]
            alerts[code] = dict(
                code=code, title=title, evidence=evidence, plan=plan, key=key
            )

        # Match the original EMA at 1 s. A gap breaks continuous evidence.
        dt = s.get("elapsed_ms", 1000) / 1000
        if s.get("gap") or dt > 2.5 * s.get("period_ms", 1000) / 1000:
            self.bad.clear()
            self.good.clear()
            self.ema.clear()
            dt = 0
        decay = 0.7 ** dt
        for f in ("cpu", "ram", "busy"):
            x = s.get(f)
            if x is not None:
                self.ema[f] = (1 - decay) * x + decay * self.ema.get(f, x)
            else:
                self.ema.pop(f, None)
        s["ema"] = {k: round(v, 2) for k, v in self.ema.items()}
        psi = s["psi"]
        if self.ema.get("cpu", 0) >= 88 or psi.get("cpu", 0) >= 20:
            add(
                "cpu",
                "CPU pressure",
                f"CPU weighted average {s['ema'].get('cpu','—')}% · PSI {psi.get('cpu','—')}%",
                "Check busy processes and threads. If a background task can wait, pause it and check responsiveness.",
                "cpu",
            )
        hot = top(rows, "cpu")
        if hot and hot[0]["cpu"] >= 70:
            p = hot[0]
            add(
                "core:" + p["key"],
                "High CPU process",
                f"{p['name']} · PID {p['pid']} · {p['cpu']:.1f}% of one core",
                "Check total utilization and CPU pressure. A busy thread alone does not indicate system saturation.",
                key=p["key"],
            )
        if self.ema.get("ram", 0) >= 87 or psi.get("memory", 0) >= 5:
            add(
                "ram",
                "Memory pressure",
                f"RAM {s.get('ram')}% · PSI {psi.get('memory','—')}%",
                "Compare RSS and swap activity. Save your work before closing unused apps.",
                "rss",
            )
        for r in rows.values():
            r["io"] = r["read"] + r["write"] if min(r["read"], r["write"]) >= 0 else -1
        if self.ema.get("busy", 0) >= 90 or psi.get("io", 0) >= 10:
            add(
                "io",
                "I/O stalls",
                f"Disk busy {s.get('busy') if s.get('busy') is not None else '—'}% · PSI {psi.get('io','—')}%",
                "Check heavy readers and writers and device latency. Reschedule competing backup jobs.",
                "io",
            )
        if s.get("capacity") and s["free"] / s["capacity"] < 0.10:
            add(
                "space",
                "Root volume almost full",
                f"Available {s['free']:.2f} GiB",
                "Review large directories and move files after backing them up.",
            )
        if s["errors"] > 0:
            add(
                "network",
                "Network errors or drops",
                f"{int(s['errors'])} errors or drops in this interval",
                "Check for rising errors by interface. High throughput alone does not prove congestion.",
            )
        if s["zombies"]:
            z = next(r for r in rows.values() if r["state"] == "Z")
            add(
                "zombie",
                "Zombie process",
                f"{s['zombies']} zombie · Parent PID {z['ppid']}",
                "Check the parent and its wait() calls. Zombies have already exited and cannot receive signals.",
                key=z["key"],
            )
        if s["growth"]:
            key = max(s["growth"], key=lambda k: s["growth"][k][0])
            speed, r2 = s["growth"][key]
            if key in rows:
                add(
                    "growth:" + key,
                    "Sustained RSS growth",
                    f"{speed:.2f} MiB/s · R² {r2:.2f}",
                    "Recheck after reducing load. Growth alone does not prove a memory leak.",
                    key=key,
                )
        for code in set(self.bad) | set(alerts) | set(self.active) | set(self.good):
            if code in alerts:
                self.bad[code] += dt
                self.good[code] = 0
                if self.bad[code] >= 3:
                    a = alerts[code]
                    a["since"] = self.active.get(code, {}).get("since", s["at"])
                    self.active[code] = a
            else:
                self.bad[code] = 0
                self.good[code] += dt
                if self.good[code] >= 5:
                    self.active.pop(code, None)
                    del self.bad[code]
                    del self.good[code]
        return list(self.active.values())


def summarize(data):
    result = {}
    for k in ["cpu", "ram", "busy", "rx", "tx", "proc", "rss"]:
        pairs = [(p[k], p.get("elapsed_ms", 1000)) for p in data
                 if p.get(k) is not None and p[k] >= 0]
        duration = sum(ms for _, ms in pairs)
        if duration:
            result[k] = round(sum(x * ms for x, ms in pairs) / duration, 2)
    if data and all(p.get("work_ns", 0) > 0 and p.get("trial_id") == data[0]["trial_id"]
                    for p in data):
        result["work"] = round(sum(p["blocks"] for p in data) * 1e9 /
                               sum(p["work_ns"] for p in data), 2)
    return result


class WorkMeter:
    """Consume each worker interval once, up to the sampler's monotonic cutoff."""
    def __init__(self):
        self.samples = collections.deque(maxlen=128)
        self.previous = None

    def measure(self, cutoff):
        latest = None
        while self.samples and self.samples[0][0] <= cutoff:
            latest = self.samples.popleft()
        if not latest:
            self.previous = None
            return {}
        old, self.previous = self.previous, latest
        if not old or latest[0] <= old[0] or latest[1] < old[1]:
            return {}
        return dict(blocks=latest[1] - old[1], work_ns=latest[0] - old[0])


class Engine:
    def __init__(self, app):
        self.app = app
        self.lock = threading.RLock()
        self.window = collections.deque(maxlen=600)
        self.history = collections.deque(maxlen=100)
        self.health = Health()
        self.rows = {}
        self.data = {}
        self.worker = self.pending = None
        self.meter = WorkMeter()
        self.dropped = self.received = self.last_packet = 0
        self.last_sample_ns = None
        self.worker_id = None
        self.seq = 0
        self.period = 1000
        self.error = ""
        self.alerts = []
        self.host = platform.node()
        self.wsl = "microsoft" in platform.release().lower()
        self.sampler = None
        self.buffer = queue.Queue(maxsize=4)
        self.monitor = Monitor()
        self.changes = collections.deque(maxlen=80)
        self.pid_history = collections.deque(maxlen=60)
        self.tracked = None

    def start(self):
        self.sampler = subprocess.Popen(
            [str(self.app), "--stream"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
            errors="replace",
        )
        threading.Thread(target=self.consume, daemon=True).start()
        threading.Thread(target=self.collect, daemon=True).start()

    def enqueue(self, s, rows):
        # Single producer. Balance unfinished_tasks even for evicted packets.
        self.received += 1
        s["_packet"] = self.received
        s["_queued_ns"] = time.monotonic_ns()
        while True:
            try:
                self.buffer.put_nowait((s, rows))
                return
            except queue.Full:
                try:
                    self.buffer.get_nowait()
                except queue.Empty:
                    continue
                self.buffer.task_done()
                self.dropped += 1

    def consume(self):
        while True:
            packet=self.buffer.get()
            try:
                if packet is None: return
                s,r=packet
                start = time.monotonic_ns()
                s["queue_ms"] = (start - s.pop("_queued_ns", start)) / 1e6
                with self.lock:
                    acquired = time.monotonic_ns()
                    s["lock_ms"] = (acquired - start) / 1e6
                    self.ingest(s,r)
                    s["analysis_ms"] = (time.monotonic_ns() - acquired) / 1e6
                    self.window[-1]["analysis_ms"] = s["analysis_ms"]
                    self.error=""
            except Exception as exc:
                self.error=str(exc)
            finally:
                self.buffer.task_done()

    def collect(self):
        lines = []
        for raw in self.sampler.stdout:
            line = raw.rstrip("\n")
            if line == "BEGIN":
                lines = []
            elif line == "END":
                try:
                    s, r = parse(lines)
                    self.monitor.sample(s,r)
                    self.enqueue(s, r)
                except (ValueError, IndexError, KeyError, OSError) as exc:
                    self.error = str(exc)
            else:
                lines.append(line)
        self.buffer.put(None)
        self.buffer.join()
        self.error = "Sampler stopped. Restart the app."

    def ingest(self, s, r):
        number = s.pop("_packet", self.last_packet + 1)
        s["gap"] = number - self.last_packet - 1
        self.last_packet = number
        self.last_sample_ns = s.pop("_sample_ns", time.monotonic_ns())
        s["dropped"] = self.dropped
        if self.pending and (s["gap"] or s.get("period_ms", self.period) != self.period):
            self.log("Comparison cancelled", "Sampling interrupted or interval changed.", self.pending["key"])
            self.pending = None
        self.seq += 1
        s["seq"] = self.seq
        if self.worker and self.worker.poll() is not None:
            self.end_worker()
        if self.seq>1:
            for tag,items,old_rows in [('Started',r,self.rows),('Left process list',self.rows,r)]:
                for key in items.keys()-old_rows.keys():
                    item=items[key]
                    self.changes.appendleft([s['at'][11:19],tag,item['pid'],item['name']])
        s['states']=dict(collections.Counter(v['state'] for v in r.values()))
        s['queued']=self.buffer.qsize()
        if self.tracked:
            row=r.get(self.tracked)
            if row:
                self.pid_history.append({k:row[k] for k in ('cpu','rss','read','write','threads')} | {'at':s['at']})
        self.rows = r
        old = {v["code"] for v in self.alerts}
        self.alerts = self.health.assess(s, r)
        for alert in self.alerts:
            if alert["code"] not in old:
                self.log(alert["title"], alert["evidence"], alert["key"])
        for code in old - {a["code"] for a in self.alerts}:
            self.log("Alert cleared", code, None)
        hot = top(r, "cpu")
        s["top"] = [[p["pid"], p["name"], p["cpu"]] for p in hot]
        s["alerts"] = [a["title"] for a in self.alerts]
        self.data = s
        point = {
            k: v
            for k, v in s.items()
            if k not in ("cores", "net", "disk", "growth", "vm","devices","sensors","memory","model","os","ranges")
        }
        if self.worker:
            point.update(self.meter.measure(self.last_sample_ns))
        point["trial_id"] = self.worker_id
        point["p"] = {k: [p["cpu"], p["rss"]] for k, p in r.items()}
        # Keep per-process data only for the comparison window.
        if len(self.window) >= 6:
            self.window[-6].pop("p", None)
        self.window.append(point)
        if self.pending and self.seq >= self.pending["from"]:
            e = self.pending
            e["samples"].append(self.measured(point, e["key"]))
            if len(e["samples"]) == 5:
                e["after"] = summarize(e.pop("samples"))
                e["gone"] = bool(e["key"] and e["key"] not in r)
                self.history.appendleft(e)
                self.pending = None
                if e["action"] == "Reduce test load":
                    self.end_worker()

    def measured(self, p, k):
        cpu, ram = p.get("p", {}).get(k, [None, None])
        return dict(p, proc=cpu, rss=ram)

    def log(self, title, note, k):
        self.history.appendleft(dict(at=stamp(), action=title, note=note, key=k))

    def end_worker(self):
        if self.worker:
            self.worker.stdin.close()
            self.worker.wait(timeout=2)
        self.worker = self.worker_id = None
        self.meter = WorkMeter()

    def drain(self, w):
        with w.stdout as f:
            for line in f:
                with self.lock:
                    if w is self.worker:
                        self.meter.samples.append(tuple(map(int, line.split()[:2])))

    def protected(self):
        result = {0, 1, self.sampler.pid if self.sampler else 0}
        i = os.getpid()
        while i > 1 and i not in result:
            result.add(i)
            try:
                i = int(read_text(f"/proc/{i}/stat").rpartition(")")[2].split()[1])
            except (ValueError, IndexError):
                break
        return result

    def allowed(self, p):
        return bool(
            p
            and p["uid"] == os.getuid() != 0
            and p["pid"] not in self.protected()
            and p["state"] != "Z"
            and p["key"] != self.worker_id
            and hasattr(os, "pidfd_open")
            and hasattr(signal, "pidfd_send_signal")
        )

    def command(self, op, key):
        if op == "track":
            if key and key not in self.rows: raise ValueError("PID no longer listed.")
            self.tracked=key or None
            self.pid_history.clear()
            return
        if op in ("pin","unpin","nice"):
            if self.pending or not self.worker or self.worker_id!=key or self.worker.poll() is not None:
                raise ValueError("Start a test and wait for any active measurement to finish.")
            pid=self.worker.pid
            if op=="nice":
                old=os.getpriority(os.PRIO_PROCESS,pid)
                if old>=19: raise ValueError("Nice is already 19.")
                os.setpriority(os.PRIO_PROCESS,pid,min(19,old+5))
            else:
                cpus=os.sched_getaffinity(0)
                os.sched_setaffinity(pid,{min(cpus)} if op=="pin" else cpus)
            self.log({"pin":"Pin to one CPU","unpin":"Restore CPU set","nice":"Increase nice"}[op],f"PID {pid}",key)
            return
        if op == "period":
            if type(key) is not int or key not in (500, 1000, 2000):
                raise ValueError("Invalid sampling interval")
            if self.pending:
                raise ValueError("Wait for the comparison to finish before changing the interval.")
            self.sampler.stdin.write(str(key // 500))
            self.sampler.stdin.flush()
            self.period = key
            return
        if op == "stopdemo":
            if self.pending and self.pending["action"] == "Reduce test load":
                self.log("Comparison cancelled", "Test stopped.", self.worker_id)
                self.pending = None
            self.end_worker()
            return
        if op == "demo":
            if self.worker or self.pending:
                raise ValueError("A session is already running.")
            w = subprocess.Popen(
                [str(self.app), "--worker"],
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                text=True,
            )
            self.worker = w
            self.worker_id = (
                str(w.pid)
                + "-"
                + read_text(f"/proc/{w.pid}/stat").rpartition(")")[2].split()[19]
            )
            threading.Thread(target=self.drain, args=(w,), daemon=True).start()
            return
        if self.pending:
            raise ValueError("Wait for the current measurement to finish.")
        if len(self.window) < 5:
            raise ValueError("At least five samples are required.")
        labels = {
            "reduce": "Reduce test load",
            "pause": "Pause",
            "resume": "Resume",
            "term": "Request termination",
            "mark": "Manual change",
        }
        if op not in labels:
            raise ValueError("Invalid command.")
        p = self.rows.get(key)
        before = [self.measured(x, key) for x in list(self.window)[-5:]]
        if any(x.get("gap") or x.get("period_ms", self.period) != self.period for x in before):
            raise ValueError("Wait for five uninterrupted samples at this interval.")
        if op == "reduce":
            if (
                not self.worker
                or self.worker.poll() != None
                or key != self.worker_id
                or not all(x.get("work_ns") and x["trial_id"] == key for x in before)
            ):
                raise ValueError("Wait for five test samples.")
            self.worker.stdin.write("L")
            self.worker.stdin.flush()
        elif op != "mark":
            if not self.allowed(p):
                raise ValueError("Cannot control this PID.")
            pid = p["pid"]
            fd = os.pidfd_open(pid)
            try:
                stat = read_text(f"/proc/{pid}/stat").rpartition(")")[2].split()
                if (
                    len(stat) < 20
                    or str(pid) + "-" + stat[19] != key
                    or os.stat(f"/proc/{pid}").st_uid != os.getuid()
                ):
                    raise ValueError("Process identity changed.")
                signal.pidfd_send_signal(
                    fd,
                    {
                        "pause": signal.SIGSTOP,
                        "resume": signal.SIGCONT,
                        "term": signal.SIGTERM,
                    }[op],
                )
            finally:
                os.close(fd)
        self.pending = dict(
            action=labels[op],
            key=key,
            at=stamp(),
            note=(p["name"] + " · PID " + str(p["pid"])) if p else "Linux system",
            before=summarize(before),
            samples=[],
            **{"from": self.seq + 3},
        )

    def state(self):
        pending = None
        if self.pending:
            pending = {k: v for k, v in self.pending.items() if k != "samples"} | dict(
                n=len(self.pending["samples"])
            )
        return dict(
            age_ms=(time.monotonic_ns() - self.last_sample_ns) / 1e6 if self.last_sample_ns else None,
            host=self.host, changes=list(self.changes),tracked=self.tracked,trace=list(self.pid_history),
            period=self.period,
            wsl=self.wsl,
            now=self.data,
            alerts=self.alerts,
            rows=list(self.rows.values()),
            history=list(self.history),
            error=self.error,
            demo=self.worker_id,
            pending=pending,
            ready=bool(
                self.worker
                and len(self.window) >= 5
                and all(x.get("work_ns") and x.get("trial_id") == self.worker_id
                        and not x.get("gap") and x.get("period_ms") == self.period
                        for x in list(self.window)[-5:])
            ),
        )

    def shutdown(self):
        with self.lock:
            self.end_worker()
            if self.sampler:
                self.sampler.terminate()
                self.sampler.wait(timeout=3)
