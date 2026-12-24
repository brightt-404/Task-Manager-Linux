"""Validate actual Before/After throughput at each dashboard cadence."""
from pathlib import Path
import time
from engine import Engine


def check(period):
    engine = Engine(Path("taskmanager").resolve())
    engine.start()
    try:
        with engine.lock:
            engine.command("period", period)
            engine.command("demo", "")
        deadline = time.monotonic() + 45
        reduced = False
        while time.monotonic() < deadline:
            time.sleep(.1)
            with engine.lock:
                if not reduced and engine.state()["ready"]:
                    engine.command("reduce", engine.worker_id)
                    reduced = True
                for event in engine.history:
                    if event["action"] == "Reduce test load":
                        before = event["before"]["work"]
                        after = event["after"]["work"]
                        print(period, "ms:", before, "→", after, "blocks/s", flush=True)
                        assert before > after > 0
                        return
        raise TimeoutError("Worker comparison did not complete")
    finally:
        engine.shutdown()


if __name__ == "__main__":
    for ms in (500, 1000, 2000):
        check(ms)
