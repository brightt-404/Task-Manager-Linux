"""Read-only Linux desktop inventory. No commands from desktop entries are executed."""
import configparser
import os
import platform
import subprocess
from pathlib import Path

def inventory(page):
    if page in ('services','personal'):
        try:
            result = subprocess.run(['systemctl',*(['--user'] if page=='personal' else []),'list-units','--type=service','--all',
                '--no-legend','--no-pager','--plain'], capture_output=True, text=True,
                errors='replace', timeout=4, check=True, env=dict(os.environ, LC_ALL='C.UTF-8'))
            return [line.split(None,4) for line in result.stdout.splitlines() if line.strip()]
        except (OSError, subprocess.SubprocessError):
            return []
    if page == 'startup':
        entries = {}
        roots = os.getenv('XDG_CONFIG_DIRS','/etc/xdg').split(':')
        for base in reversed([os.getenv('XDG_CONFIG_HOME') or Path.home()/'.config', *roots]):
            for file in (Path(base)/'autostart').glob('*.desktop'):
                cfg = configparser.ConfigParser(interpolation=None,strict=False)
                try:
                    cfg.read(file,encoding='utf8')
                    item = cfg['Desktop Entry']
                    off = item.getboolean('Hidden',False) or not item.getboolean('X-GNOME-Autostart-enabled',True)
                    entries[file.name] = ['Disabled' if off else 'Enabled',item.get('Name',file.stem),
                        item.get('Exec','—'),item.get('OnlyShowIn','—'), str(file)]
                except (ValueError,KeyError,configparser.Error,OSError):
                    continue
        return sorted(entries.values())
    return platform.machine()

def change(op,key):
    """Only session services and directly owned XDG entries. Never run Exec."""
    import re, tempfile, stat
    if os.getuid()==0 or not isinstance(key,list) or len(key)!=2:
        raise ValueError("Run as a regular user.")
    name,action=key
    if op=="service":
        if action not in ('start','stop','restart') or not re.fullmatch(r'[A-Za-z0-9_][A-Za-z0-9_@.:-]*\.service',name) or not any(r[0]==name for r in inventory('personal')):
            raise ValueError("Only loaded user services are supported.")
        result=subprocess.run(['systemctl','--user','--no-ask-password',action,'--',name],capture_output=True,text=True,timeout=12)
        if result.returncode:raise ValueError(result.stderr[:240] or 'systemctl failed')
        return
    root=Path(os.getenv('XDG_CONFIG_HOME') or Path.home()/'.config')/'autostart'
    f=root/name
    if (action not in ('on','off') or Path(name).name!=name or not name.endswith('.desktop')
            or not root.is_absolute() or root.is_symlink() or root.stat().st_uid!=os.getuid()
            or not stat.S_ISREG(f.lstat().st_mode) or f.stat().st_uid!=os.getuid()):
        raise ValueError("Only personal .desktop files owned by this user can be edited.")
    raw=f.read_text(encoding='utf8')
    lines=raw.splitlines()
    if '[Desktop Entry]' not in lines: raise ValueError("Missing Desktop Entry.")
    a=lines.index('[Desktop Entry]')+1
    b=next((i for i in range(a,len(lines)) if lines[i].startswith('[')),len(lines))
    flags=['Hidden='+('false' if action=='on' else 'true'),'X-GNOME-Autostart-enabled='+('true' if action=='on' else 'false')]
    lines[a:b]=flags+[x for x in lines[a:b] if not re.match(r'^\s*(Hidden|X-GNOME-Autostart-enabled)\s*=',x,re.I)]
    with tempfile.NamedTemporaryFile(dir=root,prefix='.et4291-',suffix='.bak',delete=False,mode='w',encoding='utf8') as bak:bak.write(raw)
    with tempfile.NamedTemporaryFile(dir=root,delete=False,mode='w',encoding='utf8') as tmp:
        tmp.write('\n'.join(lines)+'\n')
        os.fchmod(tmp.fileno(),f.stat().st_mode & 0o777)
    os.replace(tmp.name,f)
