"""Measure the real sampler + engine, then compare identical synthetic PID streams."""
import argparse
import math
import os
from pathlib import Path
import threading
import time

from engine import Engine, parse
from observe import fields


def percentile(values, fraction):
    return sorted(values)[math.ceil(len(values) * fraction) - 1]


def usage(pid):
    stat = Path(f"/proc/{pid}/stat").read_text().rpartition(")")[2].split()
    cpu = (int(stat[11]) + int(stat[12])) / os.sysconf("SC_CLK_TCK")
    return cpu, int(fields(f"/proc/{pid}/status")["VmRSS"].split()[0]) / 1024


def live(seconds, period):
    engine = Engine(Path("taskmanager").resolve())
    engine.start()
    try:
        with engine.lock:
            engine.command("period", period)
        pids = [os.getpid(), engine.sampler.pid]
        baseline = sum(usage(pid)[0] for pid in pids)
        start = time.monotonic()
        time.sleep(seconds)
        finish = [usage(pid) for pid in pids]
        duration = time.monotonic() - start
        with engine.lock:
            points = list(engine.window)
        if not points:
            raise RuntimeError("No samples collected")
        print(f"Live: {len(points)} samples, {points[-1]['count']} processes, "
              f"CPU {(sum(c for c, _ in finish) - baseline) * 100 / duration:.2f}% of one core, "
              f"final RSS sum {sum(r for _, r in finish):.1f} MiB, drops {engine.dropped}")
        for key in ("scan_ms", "queue_ms", "lock_ms", "analysis_ms", "elapsed_ms"):
            values = [p[key] for p in points]
            print(key, "p50/p95", *(round(percentile(values, q), 4) for q in (.5, .95)))
    finally:
        engine.shutdown()


def replay(size, frames, threaded):
    # Deliberately block rather than evict here so both modes do identical work.
    lines = [f"P\t{i}\t1\t5\t20\t2\tS\t123\tjob\t1000\t1\t0" for i in range(1, size+1)]
    engine = Engine(None)
    waits = []
    if threaded:
        consumer = threading.Thread(target=engine.consume, daemon=True)
        consumer.start()
    start = time.monotonic()
    for _ in range(frames):
        packet = parse(lines)
        if threaded:
            engine.buffer.put(packet, timeout=10)
        else:
            engine.ingest(*packet)
    if threaded:
        engine.buffer.put(None, timeout=10)
        consumer.join(10)
        assert not consumer.is_alive() and engine.buffer.unfinished_tasks == 0
        waits = [p["lock_ms"] for p in engine.window]
    elapsed = time.monotonic() - start
    assert engine.seq == frames and len(engine.rows) == size and not engine.error
    print(f"{size} PIDs × {frames} frames, {'queued' if threaded else 'serial'}: "
          f"{size * frames / elapsed:,.0f} rows/s", end="")
    if waits:
        print(f", p95 state lock {percentile(waits, .95):.5f} ms (last {len(waits)} frames)", end="")
    print()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--seconds", type=int, default=12)
    parser.add_argument("--period", type=int, choices=(500, 1000, 2000), default=500)
    parser.add_argument("--frames", type=int, default=100)
    args = parser.parse_args()
    if not 5 <= args.seconds <= 300 or not 1 <= args.frames <= 10000:
        parser.error("Use 5–300 seconds and 1–10000 frames")
    live(args.seconds, args.period)
    for size in (100, 500, 1000):
        for queued in (False, True):
            replay(size, args.frames, queued)
