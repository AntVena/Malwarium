"""Open one page in a headless browser with a probe script in it, and wait for the report the
probe posts back to /probe. What check_pedia_page.py and check_pages.py both stand on."""
import http.server
import json
import os
import shutil
import subprocess
import tempfile
import threading
from pathlib import Path

BROWSERS = ("google-chrome", "google-chrome-stable", "chromium", "chromium-browser",
            "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
            "/opt/pw-browsers/chromium")
TIMEOUT_S = 40
MIME = {".html": "text/html", ".js": "text/javascript", ".css": "text/css",
        ".json": "application/json", ".wasm": "application/wasm", ".png": "image/png",
        ".ttf": "font/ttf"}


def browser():
    """The browser to use, or None. $CHROME names one this doesn't find."""
    for name in (os.environ.get("CHROME", ""), *BROWSERS):
        found = name and shutil.which(name)
        if found:
            return found
    return None


class Site(http.server.BaseHTTPRequestHandler):
    """Serves `root` with `probe` put into every page ahead of `probe_before`: the end of the
    page to run after its scripts, sooner to run ahead of them. A subclass adds routes by
    overriding `answer`."""
    root = Path()
    probe = ""
    probe_before = b"</body>"
    missing = set()
    report = None
    done = threading.Event()

    def log_message(self, *_):
        pass

    def reply(self, status, mime, body):
        self.send_response(status)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def answer(self, path):
        """True when a subclass has dealt with the request itself."""
        return path == "favicon.ico" and (self.reply(404, "text/plain", b"") or True)

    def do_GET(self):
        path = self.path.split("?")[0].lstrip("/")
        if not path or path.endswith("/"):
            path += "index.html"
        if self.answer(path):
            return
        file = self.root / path
        if not file.is_file():
            Site.missing.add(path)
            self.reply(404, "text/plain", b"")
            return
        body = file.read_bytes()
        if file.suffix == ".html":
            body = body.replace(self.probe_before, self.probe.encode() + self.probe_before, 1)
        self.reply(200, MIME.get(file.suffix, "text/plain"), body)

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        self.reply(200, "text/plain", b"ok")
        if self.path == "/probe":
            Site.report = json.loads(body)
            Site.done.set()


def visit(chrome, site, path=""):
    """Open `path` of `site` in a fresh browser profile. Returns what the probe posted, or
    None if it never did."""
    Site.done.clear()
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), site)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
        run = subprocess.Popen(
            [chrome, "--headless", "--no-sandbox", "--disable-gpu", "--no-first-run",
             "--no-proxy-server", "--remote-debugging-port=0", f"--user-data-dir={profile}",
             f"http://127.0.0.1:{server.server_port}/{path}"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        finished = Site.done.wait(TIMEOUT_S)
        run.terminate()
        run.wait()
    server.shutdown()
    return Site.report if finished else None
