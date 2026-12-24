"""Read-only Linux observations. Unknown values remain None."""
import os, pwd, re, time, platform, functools, math
from pathlib import Path
from graphlib import TopologicalSorter, CycleError

def text(path):
    try:
        return Path(path).read_text(errors="replace").strip()
    except OSError:
        return ""

def number(path, scale=1):
    try:
        value=float(text(path))/scale
        if math.isfinite(value): return round(value,3)
    except ValueError:
        pass

@functools.lru_cache(1024)
def user(uid):
    try: return pwd.getpwuid(int(uid)).pw_name
    except (KeyError,OverflowError,OSError): return str(uid)

def fields(path):
    return {k:v.strip() for k,sep,v in (s.partition(':') for s in text(path).splitlines()) if sep}

def inspect_pid(pid, birth, panel="all"):
    root=Path('/proc')/str(pid)
    def status(): return text(root/'stat').rpartition(')')[2].split()
    st=status()
    if len(st)<39 or st[19]!=birth: return {}
    info=fields(root/'status')
    policy={'0':'OTHER','1':'FIFO','2':'RR','3':'BATCH','5':'IDLE','6':'DEADLINE','7':'EXT'}
    fds=[]
    if panel in ("all", "files", "sockets"):
        try:
            for f in sorted((root/'fd').iterdir(), key=lambda f:int(f.name))[:256]:
                try:
                    path=os.readlink(f)
                    meta=fields(root/'fdinfo'/f.name)
                    fds.append([f.name,path,meta.get('pos'),meta.get('flags')])
                except OSError: continue
        except OSError: pass
    keys=['VmSize','VmRSS','RssAnon','RssFile','RssShmem','VmSwap','VmPTE','VmHWM','voluntary_ctxt_switches','nonvoluntary_ctxt_switches']
    result=dict(sockets=endpoints(root,fds) if panel in ("all", "sockets") else [],files=fds,policy=policy.get(st[38],st[38]),nice=st[16],priority=st[15],
        affinity=info.get('Cpus_allowed_list'),lastcpu=st[36],minor=st[7],major=st[9],
        memory={k:info.get(k) for k in keys},wait=text(root/'wchan') or None,
        sched=(text(root/'schedstat').split() or [])[:3])
    if panel in ("all", "pages"):
        rollup = fields(root / "smaps_rollup")
        result["memory"]["Pss"] = rollup.get("Pss")
        private = [rollup.get(k, "").split() for k in ("Private_Clean", "Private_Dirty")]
        result["memory"]["Uss"] = (str(sum(int(x[0]) for x in private)) + " kB"
                                   if all(x and x[0].isdigit() for x in private) else None)
    if panel == "locks":
        try:
            graph = wait_graph(Path("/proc/locks").read_text())
            result["edges"] = [e for e in graph["edges"] if str(pid) in e[:2]]
        except OSError:
            result["edges"] = None
    result["observed"] = time.monotonic()
    return result if status()[19:20]==[birth] else {}

def wait_graph(raw):
    # An arrow at depth d waits for the blocker at d-1 in /proc/locks.
    owners={};edges=[];graph={};held=0
    for line in raw.splitlines():
        parts=line.split()
        if len(parts)<8:continue
        depth=parts.count('->')
        p=parts[1+depth:]
        if len(p)<7 or not p[3].isdigit() or int(p[3])<=0:continue
        ident=parts[0]
        if not depth:
            held+=1
            owners={0:(ident,p[3])}
        else:
            parent=owners.get(depth-1)
            owners[depth]=(ident,p[3])
            if not parent or parent[0]!=ident:continue
            target=parent[1]
            edges.append([p[3],target,p[0],p[2],p[4],p[5],p[6]])
            graph.setdefault(p[3],set()).add(target)
    try:
        tuple(TopologicalSorter(graph).static_order())
        cycle=[]
    except CycleError as e:cycle=e.args[1]
    return dict(held=held,edges=edges,cycle=cycle)

def ipc():
    try: locks=wait_graph(Path('/proc/locks').read_text())
    except OSError: locks=dict(held=None,edges=[],cycle=[])
    pipes={}
    for folder in Path('/proc').glob('[0-9]*'):
        try:
            if folder.stat().st_uid!=os.getuid():continue
            for f in (folder/'fd').iterdir():
                try: path=os.readlink(f)
                except OSError:continue
                if path.startswith('pipe:['):pipes.setdefault(path,set()).add(folder.name)
        except OSError:continue
    locks['pipes']=[[k,', '.join(sorted(v))] for k,v in pipes.items() if len(v)>1]
    return locks

class Monitor:
    def __init__(self):
        self.previous={}
        self.limits={}
        cpu=fields('/proc/cpuinfo')
        self.model=cpu.get('model name',platform.machine())
        fields_os=text('/etc/os-release')
        self.os=next((x[12:].strip('"') for x in fields_os.splitlines() if x.startswith('PRETTY_NAME=')),'Linux')
        self.thermal=[]
        for f in Path('/sys/class/hwmon').glob('hwmon*/temp*_input'):
            name=text(f.parent/'name')
            label=text(str(f).replace('_input','_label')) or f.name
            self.thermal.append((f,name+' · '+label))
        if not self.thermal:
            self.thermal=[(f,text(f.parent/'type')) for f in Path('/sys/class/thermal').glob('thermal_zone*/temp')]
        self.gpu=list(Path('/sys/class/drm').glob('card[0-9]*/device/gpu_busy_percent'))
        self.energy=[f for f in Path('/sys/class/powercap').glob('*/energy_uj') if text(f.parent/'name').startswith('package-')]
        self.disks={}
    def sample(self,s,r):
        s['os']=self.os;s['model']=self.model
        s['page']=os.sysconf('SC_PAGE_SIZE')
        mem=fields('/proc/meminfo')
        s['memory']={k:round(int(mem[k].split()[0])/1024,1) for k in ('Cached','Buffers','Shmem','Slab','Dirty','PageTables') if k in mem}
        for row in r.values(): row['user']=user(row['uid'])
        readings=[]
        for f,label in self.thermal[:48]:
            v=number(f,1000)
            if v is not None and -40<=v<=180: readings.append((label,v))
        s['sensors']=readings
        s['temp']=max((v for _,v in readings),default=None)
        s['gpu']=max((v for v in map(number,self.gpu) if v is not None and 0<=v<=100),default=None)
        mhz=[float(v) for v in re.findall(r'cpu MHz\s*:\s*([0-9.]+)',text('/proc/cpuinfo'))]
        s['ghz']=round(sum(mhz)/len(mhz)/1000,3) if mhz else number('/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq',1e6)
        watts=[]
        for f in self.energy:
            x=number(f);t=time.monotonic()
            if x is None:continue
            if f in self.previous:
                last,when=self.previous[f]
                if x>=last and t>when:watts.append((x-last)/1e6/(t-when))
            self.previous[f]=x,t
        s['power']=round(sum(watts),2) if watts and len(watts)==len(self.energy) else None
        for k in ('temp','gpu','power','ghz'):
            v=s[k]
            if v is not None:
                lo,hi=self.limits.get(k,(v,v))
                self.limits[k]=min(lo,v),max(hi,v)
        s['ranges']=self.limits.copy()
        for d,*_ in s['disk']:
            b=Path('/sys/block')/d
            if d not in self.disks:
                sched=re.search(r'\[([^]]+)\]',text(b/'queue/scheduler'))
                self.disks[d]=[d,text(b/'device/model') or None,{'0':'Non-rotating','1':'Rotating'}.get(text(b/'queue/rotational')),number(b/'size',2**21),sched[1] if sched else None,number(b/'queue/logical_block_size')]
        s['devices']=[self.disks[d[0]] for d in s['disk']]

def endpoints(root,fds):
    """Match a process's socket FDs with local kernel tables, no active probes."""
    import socket,sys
    def address(token):
        host,port=token.split(':')
        raw=b''.join(int(host[i:i+8],16).to_bytes(4,sys.byteorder) for i in range(0,len(host),8))
        ip=socket.inet_ntop(socket.AF_INET if len(raw)==4 else socket.AF_INET6,raw)
        return (ip if len(raw)==4 else '['+ip+']')+':'+str(int(port,16))
    sockets={path[8:-1]:fd for fd,path,*_ in fds if path.startswith('socket:[')}
    rows=[]
    states=['—','ESTABLISHED','SYN_SENT','SYN_RECV','FIN_WAIT1','FIN_WAIT2','TIME_WAIT','CLOSE','CLOSE_WAIT','LAST_ACK','LISTEN','CLOSING','NEW_SYN_RECV']
    if sockets:
        for proto in ['tcp','tcp6','udp','udp6']:
            for line in text(root/'net'/proto).splitlines()[1:]:
                p=line.split()
                if len(p)<10 or p[9] not in sockets:continue
                try:
                    state=states[int(p[3],16)] if proto.startswith('tcp') else '—'
                    rows.append([sockets[p[9]],proto.upper(),address(p[1]),address(p[2]),state])
                except (IndexError,ValueError,OSError):continue
    return rows
