import os
import threading
import unittest
from pathlib import Path
from unittest.mock import patch

from engine import Engine, Health, WorkMeter, detail, parse, summarize
from observe import inspect_pid


class UpgradeTests(unittest.TestCase):
    def test_durations(self):
        for ms in (500, 1000, 2000):
            h = Health()
            for elapsed in range(ms, 4001, ms):
                s, r = parse([f"INTERVAL\t{ms}\t{ms}", "S\tcpu\t26"])
                self.assertEqual(bool(h.assess(s, r)), elapsed >= 3000)
            for elapsed in range(ms, 6001, ms):
                s, r = parse([f"INTERVAL\t{ms}\t{ms}"])
                self.assertEqual(bool(h.assess(s, r)), elapsed < 5000)

    def test_ema_same_wall_time(self):
        for ms in (500, 1000, 2000):
            h = Health()
            h.assess(*parse(["C\tcpu\t40"]))
            for _ in range(2000 // ms):
                h.assess(*parse([f"INTERVAL\t{ms}\t{ms}", "C\tcpu\t100"]))
            self.assertAlmostEqual(h.ema["cpu"], 70.6)

    def test_no_duplicate_work(self):
        meter = WorkMeter()
        meter.samples.extend([(1, 10), (2, 15), (3, 21), (6, 31)])
        self.assertFalse(meter.measure(1))
        self.assertEqual(meter.measure(3), dict(blocks=11, work_ns=2))
        self.assertFalse(meter.measure(4))
        self.assertFalse(meter.measure(6))

    def test_weighted_comparison(self):
        data = [dict(work_ns=500000000, blocks=20, trial_id="1-1", cpu=10, elapsed_ms=500),
                dict(work_ns=1500000000, blocks=30, trial_id="1-1", cpu=50, elapsed_ms=1500)]
        self.assertEqual(summarize(data), dict(work=25, cpu=40))
        data[1]["trial_id"] = "1-2"
        self.assertNotIn("work", summarize(data))

    def test_overflow_and_history(self):
        e = Engine(None)
        for _ in range(5):
            e.ingest(*parse([]))
        e.command("mark", "")
        e.received = e.last_packet
        for cpu in range(8):
            e.enqueue(*parse([f"C\tcpu\t{cpu}"]))
        self.assertEqual(e.dropped, 4)
        consumer = threading.Thread(target=e.consume, daemon=True)
        consumer.start()
        e.buffer.put(None, timeout=2)
        consumer.join(2)
        self.assertFalse(consumer.is_alive())
        self.assertEqual(e.buffer.unfinished_tasks, 0)
        self.assertEqual(e.error, "")
        self.assertIsNone(e.pending)
        self.assertEqual(e.history[0]["action"], "Comparison cancelled")
        self.assertEqual([p["cpu"] for p in list(e.window)[-4:]], [4,5,6,7])
        self.assertEqual(e.window[-4]["gap"], 4)
        for key in ("analysis_ms", "queue_ms", "lock_ms"):
            self.assertGreaterEqual(e.window[-1][key], 0)

    def test_live_thread_identity(self):
        pid = str(os.getpid())
        birth = Path("/proc/self/stat").read_text().rpartition(")")[2].split()[19]
        self.assertFalse(detail(pid, "-1"))
        sample = detail(pid, birth)
        main = next(t for t in sample["threads"] if t[0] == pid)
        self.assertEqual(main[4], birth)
        self.assertGreaterEqual(main[5], 0)
        self.assertEqual(sample["hz"], os.sysconf("SC_CLK_TCK"))
        with patch("observe.endpoints", side_effect=AssertionError("unexpected sockets scan")):
            self.assertNotIn("Pss", inspect_pid(pid, birth, "scheduler")["memory"])
            with patch("observe.fields", return_value={"Pss":"9 kB","Private_Clean":"2 kB","Private_Dirty":"3 kB"}):
                mem = inspect_pid(pid, birth, "pages")["memory"]
                self.assertEqual((mem["Pss"], mem["Uss"]), ("9 kB", "5 kB"))
