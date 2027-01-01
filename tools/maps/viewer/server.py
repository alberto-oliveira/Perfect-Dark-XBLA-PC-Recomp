"""The viewer's small web server: this PC only (127.0.0.1).

It builds the map (stage.py, in a process of its own), serves the page, watches the map's
file and builds again when it changes. The page asks /state once a second and fetches what
is new. If a whole build takes long, a quick one (no shadows, no paths) is shown first.
"""
import json
import os
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from . import notes as notes_mod

HERE = os.path.dirname(os.path.abspath(__file__))
UNPACKED = os.environ.get("PD_UNPACK", "F:/Workspace/pd-unpack")
OWN = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "textures")    # ours: textures/make.py
PAGES = {"/": ("index.html", "text/html"), "/viewer.js": ("viewer.js", "text/javascript"),
         "/gl.js": ("gl.js", "text/javascript"), "/notes.js": ("notes.js", "text/javascript"),
         "/style.css": ("style.css", "text/css")}
SLOW = 10           # seconds: a build slower than this gets a quick one before it


class Stage:
    """The map being looked at: builds it, and again whenever its file changes."""

    def __init__(self, source):
        self.source = source
        self.out = os.path.join(tempfile.mkdtemp(prefix="pd-viewer-"), "stage.json")
        self.rev = 0                 # goes up with every finished build
        self.building = False
        self.seconds = 0             # how long the last whole build took
        threading.Thread(target=self._watch, daemon=True).start()

    def _stamp(self):
        return os.stat(self.source).st_mtime_ns if os.path.exists(self.source) else 0

    def _build(self, quick):
        args = [sys.executable, os.path.join(HERE, "stage.py"), self.source, self.out] + (["--quick"] if quick else [])
        t = time.time()
        r = subprocess.run(args, capture_output=True, text=True)
        if r.returncode:             # stage.py reports a map's own errors itself: this is something else
            with open(self.out, "w", encoding="utf-8") as f:
                json.dump(dict(error=r.stderr[-3000:]), f)
        if not quick:
            self.seconds = time.time() - t
            print(f"built in {self.seconds:.1f} s", flush=True)
        self.rev += 1

    def _watch(self):
        seen = None
        while True:
            now = self._stamp()
            if now != seen:
                time.sleep(0.2)      # let the editor finish writing
                seen = self._stamp()
                self.building = True
                if self.seconds > SLOW:
                    self._build(quick=True)
                if self._stamp() == seen:          # changed again meanwhile: start over instead
                    self._build(quick=False)
                self.building = False
            time.sleep(0.5)


def make_handler(stage, where, port):
    hosts = {f"127.0.0.1:{port}", f"localhost:{port}"}

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def _send(self, data, kind, code=200):
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(data)

        def _json(self, obj, code=200):
            self._send(json.dumps(obj).encode(), "application/json", code)

        def _file(self, path, kind):
            try:
                with open(path, "rb") as f:
                    self._send(f.read(), kind)
            except FileNotFoundError:
                self._json(dict(error="not found"), 404)

        def _mine(self):
            """Only our own page may talk to us: another site open in the browser can't
            (its requests carry another Host, or can't carry JSON)."""
            ok = self.headers.get("Host") in hosts
            if self.command == "POST":
                ok = ok and self.headers.get("Content-Type", "").startswith("application/json")
            if not ok:
                self._json(dict(error="not allowed"), 403)
            return ok

        def do_GET(self):
            if not self._mine():
                return
            p = self.path.split("?")[0]
            if p in PAGES:
                self._file(os.path.join(HERE, PAGES[p][0]), PAGES[p][1] + "; charset=utf-8")
            elif p == "/state":
                self._json(dict(rev=stage.rev, building=stage.building, notes=notes_mod.stamp(where)))
            elif p == "/stage":
                self._file(stage.out, "application/json")
            elif p == "/notes":
                self._json(notes_mod.load_all(where))
            elif p.startswith("/notes/") and p[7:-4].isdigit():
                self._file(os.path.join(where, f"{int(p[7:-4]):03d}.png"), "image/png")
            elif p.startswith("/tex/"):
                try:
                    name = f"tex_{int(p[5:9], 16):04X}.png"
                except ValueError:
                    return self._json(dict(error="not found"), 404)
                # png/ has every texture without its transparency, png-alpha/ the see-through
                # ones with it (README.md, "The viewer", says how both are made)
                places = [f"{OWN}/{name}", f"{UNPACKED}/png-alpha/{name}", f"{UNPACKED}/png/{name}"]
                self._file(next((p for p in places if os.path.exists(p)), places[-1]), "image/png")
            else:
                self._json(dict(error="not found"), 404)

        def do_POST(self):
            if not self._mine():
                return
            data = json.loads(self.rfile.read(int(self.headers.get("Content-Length", 0))) or "{}")
            p = self.path.strip("/").split("/")
            if p == ["notes"]:
                self._json(notes_mod.create(where, data))
            elif len(p) == 2 and p[0] == "notes" and p[1].isdigit():
                if data.get("delete"):
                    notes_mod.delete(where, p[1])
                    self._json({})
                else:
                    self._json(notes_mod.update(where, p[1], "user", data.get("text"), data.get("status")))
            else:
                self._json(dict(error="not found"), 404)
    return Handler


def serve(source, port):
    """Starts the server; returns (server, address). Takes the next free port."""
    where = notes_mod.folder(source)
    stage = Stage(source)
    for p in range(port, port + 20):
        try:
            return ThreadingHTTPServer(("127.0.0.1", p), make_handler(stage, where, p)), f"http://127.0.0.1:{p}/"
        except OSError:
            continue
    raise SystemExit("no free port")
