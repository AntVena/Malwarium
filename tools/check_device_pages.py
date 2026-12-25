#!/usr/bin/env python3
"""Fill in the firmware's own setup page in a real browser and fail if it doesn't send what
was typed, or say what the device answered.

The pages are core/app/device_pages.cpp's, printed by build/dump_device_pages; the device's
side is a stand-in that answers each form twice, refusing the first try. Names and passwords
can hold any character, so the ones typed here hold the awkward ones.

    tools/check_device_pages.py              skips, saying so, where there is no browser
    tools/check_device_pages.py --require    fails there instead (CI)
"""
import json
import subprocess
import sys
from pathlib import Path
from urllib.parse import parse_qs

import headless

REPO = Path(__file__).resolve().parent.parent
PAGES_TOOL = REPO / "build" / "dump_device_pages"
SSID, PASS = "caf\u00e9 \"&' <1>", "p&=+%20'\"\\ end"
OPEN_SSID, URL = "guest", "https://new.host/a/manifest.json?x=1&y=2"
SCANS = [{"scanning": True, "networks": []},
         {"scanning": False, "networks": [{"ssid": SSID, "rssi": -40, "open": False},
                                          {"ssid": OPEN_SSID, "rssi": -60, "open": True}]}]
REFUSED = "the device's own reason"

# Each step presses a button and waits for its line to read as expected.
PROBE = r"""
<script>
var problems = [], TYPED = __TYPED__;
window.addEventListener('error', function (e) { problems.push('script error: ' + e.message); });
var $ = function (id) { return document.getElementById(id); };
function done() { fetch('/probe', {method: 'POST', body: JSON.stringify(problems)}); }
function step(list) {
  if (!list.length) return done();
  var s = list[0], t0 = Date.now();
  s.first();
  (function poll() {
    if (s.reads($(s.at).textContent)) return step(list.slice(1));
    if (Date.now() - t0 > 6000) {
      problems.push(s.name + ': the page reads "' + $(s.at).textContent + '"');
      return step(list.slice(1));
    }
    setTimeout(poll, 30);
  })();
}
function has(want) { return function (text) { return text.indexOf(want) >= 0; }; }
function press(name, button, at, want, values) {
  return {name: name, at: at, reads: has(want), first: function () {
    for (var id in values || {}) $(id).value = values[id];
    $(button).click();
  }};
}
var refused = 'Not saved: ' + TYPED.refused + '.';
step([
  press('saving with no network', 'go', 'msg', 'Pick a network first.'),
  {name: 'the network list', at: 'ssid', first: function () {}, reads: function (text) {
    return has(TYPED.ssid)(text) && !/scanning|no networks/.test(text);
  }},
  press('saving with no password', 'go', 'msg', 'needs its password', {ssid: TYPED.ssid}),
  press('a refused network', 'go', 'msg', refused, {pass: TYPED.pass}),
  press('a stored network', 'go', 'msg', 'Saved.'),
  {name: 'the password once stored', at: 'msg', first: function () {},
   reads: function () { return $('pass').value === ''; }},
  press('an open network', 'go', 'msg', 'Saved.', {ssid: TYPED.open, pass: 'left over'}),
  press('saving no tag', 'gotag', 'tagmsg', 'Type a tag first.'),
  press('a refused tag', 'gotag', 'tagmsg', refused, {tag: ' new_1 '}),
  press('a new tag', 'gotag', 'tagmsg', 'Tag set to NEW_1.'),
  press('a refused address', 'gourl', 'urlmsg', refused, {url: TYPED.url}),
  press('a new address', 'gourl', 'urlmsg', 'Now checking ' + TYPED.url),
  press('the built-in address', 'gourl', 'urlmsg', 'no built-in address', {url: ''}),
]);
</script>
"""


class Habitat(headless.Site):
    """The device's routes, as far as the setup page can tell."""
    pages = {}
    scans = []
    posts = []

    def answer(self, path):
        if path == "setup":
            self.reply(200, "text/html; charset=utf-8",
                       self.pages["setup"].replace("</body>", self.probe + "</body>").encode())
        elif path == "api/networks":
            self.reply(200, "application/json",
                       json.dumps(self.scans.pop(0) if self.scans else SCANS[1]).encode())
        else:
            return super().answer(path)
        return True

    def do_POST(self):
        if self.path == "/probe":
            super().do_POST()
            return
        body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
        first = self.path not in [p for p, _ in Habitat.posts]
        if self.path == "/api/tag":
            sent = json.loads(body)
        elif self.headers.get("Content-Type") != "application/x-www-form-urlencoded":
            sent = {}   # the device's server reads fields out of nothing else
        else:
            sent = {k: v[0] for k, v in parse_qs(body, keep_blank_values=True).items()}
        Habitat.posts.append((self.path, sent))
        if first:
            self.reply(400, "text/plain", REFUSED.encode())
        else:
            self.reply(200, "text/plain", sent.get("url", "ok").encode())


WANTED = [
    ("/api/wifi", {"ssid": SSID, "pass": PASS}),
    ("/api/wifi", {"ssid": SSID, "pass": PASS}),
    ("/api/wifi", {"ssid": OPEN_SSID, "pass": ""}),   # nothing left over from another network
    ("/api/tag", {"tag": "NEW_1"}),
    ("/api/tag", {"tag": "NEW_1"}),
    ("/api/update-source", {"url": URL}),
    ("/api/update-source", {"url": URL}),
    ("/api/update-source", {"url": ""}),
]


def main():
    chrome = headless.browser()
    if not chrome:
        print("device pages: skipped, no browser here")
        return 1 if "--require" in sys.argv else 0
    Habitat.pages = json.loads(
        subprocess.run([str(PAGES_TOOL)], capture_output=True, check=True).stdout)
    Habitat.scans = list(SCANS)
    typed = {"ssid": SSID, "pass": PASS, "open": OPEN_SSID, "url": URL, "refused": REFUSED}
    Habitat.probe = PROBE.replace("__TYPED__", json.dumps(typed).replace("<", "\\u003c"))
    problems = headless.visit(chrome, Habitat, "setup")
    if problems is None:
        problems = ["the setup page never finished"]
    for want, got in zip(WANTED, Habitat.posts):
        if want != got:
            problems.append(f"{want[0]} was sent {got}, not {want[1]}")
    if len(WANTED) != len(Habitat.posts):
        problems.append(f"{len(Habitat.posts)} saves were sent, not {len(WANTED)}")
    for p in problems:
        print(f"device pages: {p}")
    if not problems:
        print("device pages ok")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
