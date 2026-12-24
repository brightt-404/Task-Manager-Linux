"""Local ET4291 application. Data stays on the host."""

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from engine import Engine, detail
from observe import inspect_pid,ipc
import os, json, secrets, subprocess, webbrowser, shutil

root = Path(__file__).resolve().parent
key = "/" + secrets.token_urlsafe(28) + "/"
app = root / "taskmanager"
if not app.exists():
    app = root / "build/taskmanager"
engine = Engine(app)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, data, status=200, kind="application/json"):
        if not isinstance(data, bytes):
            data = json.dumps(data, ensure_ascii=False, allow_nan=False).encode()
        self.send_response(status)
        for h, v in [
            ("Content-Type", kind + "; charset=utf-8"),
            ("Cache-Control", "no-store"),
            ("Content-Length", str(len(data))),
            ("Referrer-Policy", "no-referrer"),
            ("X-Frame-Options", "DENY"),
            (
                "Content-Security-Policy",
                "default-src 'self'; style-src 'self' 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'",
            ),
        ]:
            self.send_header(h, v)
        self.end_headers()
        try:
            self.wfile.write(data)
        except (ConnectionResetError, BrokenPipeError):
            pass

    def do_GET(self):
        if not self.path.startswith(key):
            return self.reply({}, 404)
        path = self.path[len(key) :]
        for name, kind in [
            ("", "text/html"),
            ("ui.css", "text/css"),
            ("icon.svg", "image/svg+xml"),
            ("studio.js","text/javascript"),
            ("app.js", "text/javascript"),
        ]:
            if path == name:
                return self.reply(
                    (root / (name or "dashboard.html")).read_bytes(), kind=kind
                )
        if path=="ipc": return self.reply(ipc())
        if path.startswith("pid/"):
            ident, _, panel = path[4:].partition("/")
            panel = panel or "all"
            if panel not in ("all", "scheduler", "pages", "tids", "files", "sockets", "ioPanel", "locks"):
                return self.reply({}, 404)
            with engine.lock:
                if ident not in engine.rows: return self.reply({},404)
                allowed=engine.allowed(engine.rows[ident])
            pid,birth=ident.split("-")
            item=detail(pid, birth, panel in ("all", "tids"))
            extra=inspect_pid(pid, birth, panel)
            if not item or not extra: return self.reply({},404)
            return self.reply(dict(item,**extra,allowed=allowed))
        if path in ('startup','services','personal'):
            from inventory import inventory
            return self.reply(inventory(path))
        with engine.lock:
            if path == "state":
                data = engine.state()
            elif path == "window":
                data = [{k: v for k, v in x.items() if k != "p"} for x in engine.window]
            else:
                return self.reply({}, 404)
        self.reply(data)

    def do_POST(self):
        if (
            self.path != key + "action"
            or self.headers.get("Origin") != origin
            or self.headers.get("X-ET4291") != "local"
        ):
            return self.reply({}, 403)
        try:
            n = int(self.headers.get("Content-Length", 0))
            if not 0 < n < 512:
                raise ValueError("Invalid request")
            body = json.loads(self.rfile.read(n))
            if body["op"] in ("service","startup"):
                from inventory import change
                change(body["op"],body["key"])
            else:
                with engine.lock:
                    engine.command(body["op"], body["key"])
            self.reply({"ok": True})
        except (
            IndexError,
            KeyError,
            TypeError,
            ValueError,
            OSError,
            subprocess.TimeoutExpired,
        ) as e:
            self.reply({"error": str(e)}, 409)


def open_app(url):
    if os.getenv("NO_BROWSER"):
        return
    # Launch a Windows browser in app mode on WSL.
    paths = (
        [
            "/mnt/c/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
            "/mnt/c/Program Files/Google/Chrome/Application/chrome.exe",
            "/mnt/c/Program Files/Microsoft/Edge/Application/msedge.exe",
        ]
        if engine.wsl
        else []
    )
    for x in paths + [
        "google-chrome",
        "chromium",
        "chromium-browser",
        "microsoft-edge",
    ]:
        binary = shutil.which(x)
        if binary:
            try:
                subprocess.Popen(
                    [binary, "--app=" + url],
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                )
                return
            except OSError:
                pass
    if not engine.wsl:
        webbrowser.open(url)


if __name__ == "__main__":
    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    origin = "http://127.0.0.1:" + str(server.server_port)
    engine.start()
    print(origin + key, flush=True)
    print(
        "ET4291 Linux Task Manager · Ctrl+C to stop. If the window does not open, use the full link above.",
        flush=True,
    )
    try:
        open_app(origin + key)
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        engine.shutdown()
