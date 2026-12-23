import os, socket, tempfile, unittest, threading, subprocess
from pathlib import Path
from unittest.mock import patch
from engine import Engine,parse
from observe import wait_graph,inspect_pid,Monitor
from inventory import change

class V4(unittest.TestCase):
    def test_cpu_accounting(self):
        lines=subprocess.check_output(['./taskmanager','--snapshot'],text=True).splitlines()
        s,r=parse(lines)
        self.assertAlmostEqual(s['cpu'],100-s['idle']-s['wait'],delta=.15)
        self.assertAlmostEqual(sum(s[x] for x in ['usr','sys','idle','wait','steal']),100,delta=.15)
        Monitor().sample(s,r)
        self.assertGreater(s['page'],0)
        self.assertTrue(r)

    def test_identity_and_fds(self):
        me=str(os.getpid())
        birth=Path('/proc/self/stat').read_text().rpartition(')')[2].split()[19]
        self.assertFalse(inspect_pid(me,'-1'))
        with socket.socket() as sock:
            sock.bind(('127.0.0.1',0))
            sock.listen(1)
            d=inspect_pid(me,birth)
            self.assertIn('VmRSS',d['memory'])
            self.assertIn(str(sock.fileno()),[f[0] for f in d['files']])
            if Path('/proc/net/tcp').is_file() and str(os.fstat(sock.fileno()).st_ino) in Path('/proc/net/tcp').read_text():
                self.assertIn('127.0.0.1:'+str(sock.getsockname()[1]),[x[2] for x in d['sockets']])

    def test_wait_graph(self):
        a='1: POSIX ADVISORY WRITE 12 01:01:1 0 EOF\n1: -> POSIX ADVISORY WRITE 13 01:01:1 0 EOF\n'
        b='2: POSIX ADVISORY WRITE 13 01:01:2 0 EOF\n2: -> POSIX ADVISORY WRITE 12 01:01:2 0 EOF\n'
        self.assertFalse(wait_graph(a)['cycle'])
        self.assertEqual(set(wait_graph(a+b)['cycle']),{'12','13'})
        self.assertFalse(wait_graph('1: OFDLCK ADVISORY WRITE -1 01:01:2 0 EOF')['edges'])

    def test_pipeline_and_reused_pid(self):
        e=Engine(None)
        def packet(birth):
            return parse(['M\t1000\t600\t0\t0','C\tcpu\t10',f'P\t201\t1\t3\t20\t2\tR\t{birth}\tjob\t1000\t1\t0'])
        e.ingest(*packet(20))
        e.command('track','201-20')
        t=threading.Thread(target=e.consume,daemon=True)
        t.start()
        for _ in range(605):e.buffer.put(packet(20))
        e.buffer.put(packet(21))
        e.buffer.put(None)
        t.join(5)
        self.assertFalse(t.is_alive())
        self.assertEqual(e.error,'')
        self.assertEqual(e.seq,607)
        self.assertEqual(len(e.window),600)
        self.assertEqual(len(e.pid_history),60)
        self.assertNotEqual(e.pid_history[-1]['at'],None)
        self.assertEqual(len(e.changes),2)
        self.assertNotIn(e.tracked,e.rows)

    def test_worker_controls(self):
        e=Engine(Path('./taskmanager').resolve())
        with self.assertRaises(ValueError):e.command('pin','1-1')
        try:
            e.command('demo','')
            pid=e.worker.pid
            e.command('pin',e.worker_id)
            self.assertEqual(len(os.sched_getaffinity(pid)),1)
            e.command('unpin',e.worker_id)
            self.assertEqual(os.sched_getaffinity(pid),os.sched_getaffinity(0))
            old=os.getpriority(os.PRIO_PROCESS,pid)
            if old<19:
                e.command('nice',e.worker_id)
                self.assertEqual(os.getpriority(os.PRIO_PROCESS,pid),min(old+5,19))
        finally:e.shutdown()

    @unittest.skipIf(os.getuid()==0,'Non-root only')
    def test_personal_startup(self):
        with tempfile.TemporaryDirectory() as tmp,patch.dict(os.environ,XDG_CONFIG_HOME=tmp):
            root=Path(tmp)/'autostart'
            root.mkdir()
            f=root/'demo.desktop'
            original='[Desktop Entry]\nName=Test\nExec=true\n'
            f.write_text(original)
            change('startup',[f.name,'off'])
            self.assertIn('Hidden=true',f.read_text())
            self.assertEqual(next(root.glob('*.bak')).read_text(),original)
            change('startup',[f.name,'on'])
            self.assertIn('Hidden=false',f.read_text())
            with self.assertRaises(ValueError):change('startup',['../demo.desktop','off'])
            (root/'link.desktop').symlink_to(f)
            with self.assertRaises(ValueError):change('startup',['link.desktop','off'])

    def test_service_validation(self):
        with patch('inventory.inventory',return_value=[['demo.service']]),patch('inventory.subprocess.run') as run:
            with self.assertRaises(ValueError):change('service',['unknown.service','stop'])
            run.assert_not_called()
            if os.getuid():
                run.return_value.returncode=0
                change('service',['demo.service','restart'])
                self.assertIn('--user',run.call_args.args[0])

class SamplingInterval(unittest.TestCase):
    def test_interval_protocol(self):
        from io import StringIO
        from types import SimpleNamespace
        app=Engine(None)
        app.sampler=SimpleNamespace(stdin=StringIO())
        for ms in (500,1000,2000):
            app.command('period',ms)
            self.assertEqual(app.period,ms)
        self.assertEqual(app.sampler.stdin.getvalue(),'124')
        for invalid in (0,750,3*500,2500,'1000',True):
            with self.assertRaises(ValueError):
                app.command('period',invalid)
        self.assertEqual(app.sampler.stdin.getvalue(),'124')
