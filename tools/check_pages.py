#!/usr/bin/env python3
"""Run the publish host's pages (pages/) in a real browser and fail if one lets a visitor
down. There is no board on the end of the cable: the flasher is given a stand-in port.

  - the landing page and the flasher both show the version the manifest names;
  - the flasher keeps its way past an empty device list, writes nothing when the firmware
    that arrived isn't the one published, and reports what the device says about its card;
  - the demo opens on a raised pet whatever the browser has stored, or won't store, and
    leaves the browser's own shortcuts alone.

    tools/check_pages.py              the pages as they stand; no browser or no demo skips
                                      that part and says so
    tools/check_pages.py --require    no browser fails (CI's gates)
    tools/check_pages.py --built DIR  a finished publish, demo included (publish.yml)
"""
import json
import sys
from pathlib import Path

import headless

REPO = Path(__file__).resolve().parent.parent
MANIFEST = {"artifacts": [
    {"id": "firmware", "version": "9.8.7", "url": "http://elsewhere.invalid/mal-9.8.7.bin",
     "size": 5, "sha256": "0" * 64}]}
SEED_PET = "cuttlefork"   # tools/gen_demo_save.cpp's kSeedPetId

# Every probe polls for what it expects and posts at the end; a page that never gets there
# is reported as the step it was stuck on.
COMMON = r"""
<script>
var steps = [], $ = function (id) { return document.getElementById(id); };
var problems = [];
window.addEventListener('error', function (e) { problems.push('script error: ' + e.message); });
function until(what, test, then) { steps.push([what, test, then]); }
function run() {
  var t0 = Date.now();
  (function poll() {
    if (!steps.length) return post();
    var s = steps[0];
    if (s[1]()) { steps.shift(); if (s[2]) s[2](); t0 = Date.now(); }
    else if (Date.now() - t0 > 12000) { problems.push('never: ' + s[0]); return post(); }
    setTimeout(poll, 50);
  })();
}
function post() { fetch('/probe', {method: 'POST', body: JSON.stringify(problems)}); }
function shown(id) { return !$(id).hidden && $(id).offsetParent !== null; }
</script>
"""

HOME = r"""<script>
until('the published version', function () { return /9\.8\.7/.test($('published').innerText) &&
                                                   /9\.8\.7/.test($('stamp').innerText); });
run();
</script>"""

# A port that records whether it was opened, and answers the card command with ANSWER.
SERIAL = r"""<script>
var opened = 0, picked = [], dismiss = false;
function fakePort() {
  var out;
  return {
    getInfo: function () { return {usbVendorId: 0x303a, usbProductId: 0x1001}; },
    open: function () {
      opened++;
      this.readable = new ReadableStream({start: function (c) { out = c; }});
      this.writable = new WritableStream({write: function () {
        out.enqueue(new TextEncoder().encode(ANSWER));
      }});
      return Promise.resolve();
    },
    setSignals: function () { return Promise.resolve(); },
    close: function () { return Promise.resolve(); }
  };
}
var port = fakePort();
Object.defineProperty(navigator, 'serial', {value: {
  requestPort: function (o) {
    picked.push(o);
    return dismiss ? Promise.reject(new DOMException('none', 'NotFoundError'))
                   : Promise.resolve(port);
  },
  getPorts: function () { return Promise.resolve([port]); }
}});
</script>"""

FLASH = r"""<script>
var ANSWER = '';
until('the version on the FLASH button', function () { return /9\.8\.7/.test($('go').innerText); },
      function () { dismiss = true; $('go').click(); });
until("a way past an empty device list", function () { return picked.length === 1 && shown('unfiltered'); },
      function () { $('unfiltered').click(); });
until('the unfiltered list', function () { return picked.length === 2 && !picked[1].filters; },
      function () { dismiss = false; $('go').click(); });
until('a damaged download refused', function () {
  return shown('result-err') && /Nothing was written/.test($('err-text').innerText);
}, function () { if (opened) problems.push('the board was opened for a damaged download'); });
run();
</script>"""

CARD = r"""<script>
var ANSWER = %s;
until('the page ready', function () { return shown('sdonly') && !$('go').disabled; },
      function () { $('sdonly').click(); });
until('the answer about the card', function () { return shown('%s'); }, function () {
  if ($('%s').innerText.indexOf('%s') < 0) problems.push('says: ' + $('%s').innerText);
});
run();
</script>"""

DEMO = r"""<script>
var KEY = 'malwarium.save.v1', petHex = '%s';
function save() { try { return localStorage.getItem(KEY); } catch (e) { return null; } }
until('the engine running', function () { return /running/.test($('stamp').innerText); }, function () {
  var copy = new KeyboardEvent('keydown', {code: 'KeyC', ctrlKey: true, cancelable: true, bubbles: true});
  window.dispatchEvent(copy);
  if (copy.defaultPrevented) problems.push('Ctrl+C goes to the game');
  var c = new KeyboardEvent('keydown', {code: 'KeyC', cancelable: true, bubbles: true});
  window.dispatchEvent(c);
  if (!c.defaultPrevented) problems.push('C does not reach the game');
  window.dispatchEvent(new KeyboardEvent('keyup', {code: 'KeyC'}));
});
until('a picture', function () {
  var px = $('screen').getContext('2d').getImageData(0, 0, 240, 240).data, seen = {};
  for (var i = 0; i < px.length; i += 4) seen[px[i] + ',' + px[i + 1] + ',' + px[i + 2]] = 1;
  return Object.keys(seen).length > 3;
});
if (!window.BLOCKED)
  until('the raised pet saved', function () { return (save() || '').indexOf(petHex) >= 0; });
run();
</script>"""

BLOCKED = r"""<script>
window.BLOCKED = 1;
Object.defineProperty(window, 'localStorage', {get: function () {
  throw new DOMException('denied', 'SecurityError');
}});
</script>"""


class Host(headless.Site):
    """The publish host: the pages, one manifest, and artifacts that are not what it says."""
    probe_before = b"<footer"   # ahead of the page's scripts, which the stand-ins must beat

    def answer(self, path):
        if path == "manifest.json":
            self.reply(200, "application/json", json.dumps(MANIFEST).encode())
        elif path.endswith(".bin"):
            self.reply(200, "application/octet-stream", b"wrong")
        else:
            return super().answer(path)
        return True


def stored(hexed):
    return f"<script>localStorage.setItem('malwarium.save.v1', '{hexed}');</script>"


def card(answer, box, says):
    return CARD % (json.dumps(answer), box, box, says, box) + SERIAL


def visits(with_demo):
    """(what it is, path, probe) for every page state worth opening."""
    yield "home", "", HOME
    yield "flash", "flash/", FLASH + SERIAL
    yield ("flash, a card formatted", "flash/",
           card("MALSD BUSY\r\nMALSD OK 15193MB\r\n", "sd-ok", "15193MB"))
    yield ("flash, a card asked for too late", "flash/",
           card("MALSD REFUSED window - replug\r\n", "sd-err", "first two minutes"))
    if not with_demo:
        return
    demo = DEMO % SEED_PET.encode().hex()
    old = b"MAL1" + (1).to_bytes(2, "little")
    yield "demo, a first visit", "play/", demo
    yield "demo, a save too old to read", "play/", stored((old + bytes(200)).hex()) + demo
    yield "demo, a save cut short", "play/", stored(b"MAL1\x51\x00\x07".hex()) + demo
    yield "demo, storage blocked", "play/", BLOCKED + demo


def main():
    args = sys.argv[1:]
    built = Path(args[args.index("--built") + 1]).resolve() if "--built" in args else None
    Host.root = built or REPO / "pages"
    chrome = headless.browser()
    if not chrome:
        print("pages: skipped, no browser here")
        return 1 if built or "--require" in args else 0
    with_demo = bool(built) or (Host.root / "play/malwarium.wasm").is_file()
    problems = []
    for name, path, probe in visits(with_demo):
        Host.probe = COMMON + probe
        report = headless.visit(chrome, Host, path)
        if report is None:
            report = [f"no answer within {headless.TIMEOUT_S}s"]
        problems += [f"{name}: {p}" for p in report]
    problems += [f"missing file {p}" for p in sorted(Host.missing)]
    for p in problems:
        print(f"pages: {p}")
    if not problems:
        print("pages ok" if with_demo else "pages ok (demo not built, not opened)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
