import os, signal, subprocess, unittest, time
from engine import Engine, parse


class SystemTest(unittest.TestCase):
    def setUp(self):
        self.app = Engine(None)

    def feed(self, cpu=10, proc=1, start=20, extras=(), n=1):
        for i in range(n):
            s, r = parse(
                [
                    f"C\tcpu\t{cpu}",
                    "M\t1000\t600\t0\t0",
                    f"P\t201\t1\t{proc}\t20\t2\tR\t{start}\tjob\t1000\t1\t0",
                    *extras,
                ]
            )
            self.app.ingest(s, r)

    def test_missing(self):
        self.feed()
        self.assertIsNone(self.app.data["busy"])
        self.assertIsNone(self.app.data["rx"])

    def test_pressure(self):
        self.feed(cpu=95, n=2)
        self.assertFalse(self.app.alerts)
        self.feed(cpu=99)
        self.assertEqual(self.app.alerts[0]["code"], "cpu")
        self.feed(n=9)
        self.assertFalse(self.app.alerts)

    def test_identity(self):
        self.feed(proc=93, n=2)
        self.feed(proc=98, start=30)
        self.assertFalse(self.app.alerts)

    def test_io(self):
        self.feed(
            extras=["S\tio\t25", "D\tvda\t5\t8\t15\t9\t3", "N\teth0\t30\t3\t2\t4"], n=3
        )
        self.assertEqual({x["code"] for x in self.app.alerts}, {"io", "network"})
        self.assertEqual(self.app.data["read"], 5)

    def test_mark(self):
        self.feed(cpu=35, n=5)
        self.app.command("mark", "")
        self.feed(cpu=25, n=7)
        self.assertEqual(self.app.history[0]["before"]["cpu"], 35)
        self.assertEqual(self.app.history[0]["after"]["cpu"], 25)

    def test_invalid(self):
        self.feed(n=6)
        with self.assertRaises(ValueError):
            self.app.command("pause", "999-0")

    @unittest.skipUnless(
        hasattr(signal, "pidfd_send_signal")
        and hasattr(os, "pidfd_open")
        and os.getuid() != 0,
        "pidfd unavailable",
    )
    def test_owned_child(self):
        self.feed(n=6)
        child = subprocess.Popen(["sleep", "30"])
        try:
            from pathlib import Path

            def stat():
                return (
                    Path("/proc/" + str(child.pid) + "/stat")
                    .read_text()
                    .split(") ")[1]
                    .split()
                )

            key = str(child.pid) + "-" + stat()[19]
            p = dict(key=key, uid=os.getuid(), state="S", name="sleep", pid=child.pid)
            self.app.rows = {key: p}
            self.app.command("pause", key)
            time.sleep(0.08)
            self.assertEqual(stat()[0], "T")
            self.app.pending = None
            self.app.command("resume", key)
            time.sleep(0.08)
            self.assertNotEqual(stat()[0], "T")
            self.app.pending = None
            self.app.command("term", key)
            child.wait(timeout=2)
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()
