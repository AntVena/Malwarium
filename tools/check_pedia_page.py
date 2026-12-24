#!/usr/bin/env python3
"""Run the web 'Pedia in a real browser on the state the engine sends, and fail if a page
breaks.

The rest of the suite stops at the JSON. This serves web/ the way the habitat does (no
fixture, one state payload from build/dump_pedia_state), opens it headless and checks:

  - a state request that goes unanswered says so, and is asked again: a catalogue drawn
    without the save would read as an empty one;
  - every page draws, with no script error, no missing file and no "undefined" in the text,
    on that save and again with every record in it revealed;
  - the device and the site name the same creatures, items, moves and the rest;
  - every field the device sends is one the page reads, and the other way round.

    tools/check_pedia_page.py              skips, saying so, where there is no browser
    tools/check_pedia_page.py --require    fails there instead (CI)
"""
import json
import re
import subprocess
import sys
from pathlib import Path

import headless

REPO = Path(__file__).resolve().parent.parent
WEB = REPO / "web"
STATE_TOOL = REPO / "build" / "dump_pedia_state"
# Each reveal map's fullest word.
REVEALED = {"pets": "hatched", "malbeasts": "defeated", "items": "unlocked", "mods": "unlocked",
            "moves": "owned", "recipes": "known", "achievements": "complete"}

# Runs inside the page, after app.js. Walks every route once the state has landed and posts
# back what it saw.
PROBE = r"""
<script>
(function () {
  var D = window.PEDIA_DATA, out = {problems: [], waiting: []};
  var say = function (m) { out.problems.push(m); };
  window.addEventListener('error', function (e) { say('script error: ' + e.message); });
  var text = function () { return document.getElementById('view').innerText; };
  var MAPS = [['pets', D.creatures, 'id'], ['malbeasts', D.malbeasts, 'id'],
              ['items', D.items, 'id'], ['mods', D.mods, 'id'], ['moves', D.moves, 'id'],
              ['recipes', D.recipes, 'output'], ['achievements', D.achievements, 'key']];

  function compareNames(state) {
    MAPS.forEach(function (m) {
      var site = m[1].map(function (row) { return row[m[2]]; });
      site.forEach(function (id) { if (!(id in state[m[0]])) say('device never sends ' + m[0] + '.' + id); });
      Object.keys(state[m[0]]).forEach(function (id) {
        if (site.indexOf(id) < 0) say('site has no ' + m[0] + '.' + id);
      });
    });
  }

  function walk() {
    var routes = ['', 'index', 'items', 'food', 'moves', 'ach', 'archive', 'tag', 'constructor']
      .concat(D.creatures.map(function (c) { return 'entry/' + c.id; }),
              D.malbeasts.map(function (b) { return 'beast/' + b.id; }));
    (function next() {
      if (!routes.length) { send(); return; }
      var route = routes.shift();
      location.hash = '#/' + route;
      setTimeout(function () {
        var t = text(), odd = t.match(/.{0,30}(undefined|NaN\b|\[object).{0,30}/);
        if (t.length < 20 || (window.PROBE_ALL && /FILE ENCRYPTED/.test(t))) say('#/' + route + ' has nothing on it');
        if (odd) say('#/' + route + ' shows "' + odd[0] + '"');
        document.querySelectorAll('.kitcell').forEach(function (b) { b.click(); });
        next();
      }, 15);
    })();
  }

  function send() { fetch('/probe', {method: 'POST', body: JSON.stringify(out)}); }

  // What stands on the screen until the pet's name does.
  (function wait() {
    if (/PAYPUP/.test(text())) {
      fetch('/pedia_state.json').then(function (r) { return r.json(); }).then(compareNames).then(walk);
      return;
    }
    if (out.waiting.indexOf(text()) < 0) out.waiting.push(text());
    setTimeout(wait, 50);
  })();
})();
</script>
"""


class Habitat(headless.Site):
    """The device's routes, as far as the page can tell. The first state ask is hung up on."""
    root = WEB
    state = b""
    asks = 0

    def answer(self, path):
        if path == "pedia_state.json":
            Habitat.asks += 1
            if Habitat.asks == 1:
                self.close_connection = True
            else:
                self.reply(200, "application/json", self.state)
        elif path == "api/networks":
            self.reply(200, "application/json", b'{"scanning":false,"networks":[]}')
        elif path.startswith("fixtures/"):
            self.reply(404, "text/plain", b"")
        else:
            return super().answer(path)
        return True


def field_problems(state):
    """Top-level fields, and the pet card's, that only one of the two sides knows."""
    page = (WEB / "app.js").read_text(encoding="utf-8")
    names = list(state) + list(state["active_pet"])
    unread = [n for n in names if f".{n}" not in page and f"'{n}'" not in page]
    unsent = set(re.findall(r"\bS\.(\w+)", page)) - set(state)
    unsent |= set(re.findall(r"\bpet\.(\w+)", page)) - set(state["active_pet"])
    return ([f"the device sends {n}, which no page reads" for n in unread] +
            [f"a page reads {n}, which the device never sends" for n in sorted(unsent)])


def visit(chrome, state, hang_up_first):
    """Open the page on `state`. Returns what the page reported, or None if it never did."""
    Habitat.state = json.dumps(state).encode()
    Habitat.asks = 0 if hang_up_first else 1
    Habitat.probe = PROBE if hang_up_first else "<script>window.PROBE_ALL = 1;</script>" + PROBE
    return headless.visit(chrome, Habitat)


def waiting_problems(seen):
    """What stood on the screen while the first state request went unanswered."""
    seen = " ".join(seen)
    if "NO ANSWER" not in seen:
        yield "an unanswered state request is not shown as one"
    if "DECRYPTION PROGRESS" in seen:
        yield "the catalogue is drawn before the save arrives"


def main():
    chrome = headless.browser()
    if not chrome:
        print("pedia page: skipped, no browser here")
        return 1 if "--require" in sys.argv else 0
    state = json.loads(subprocess.run([str(STATE_TOOL)], capture_output=True, check=True).stdout)
    problems = field_problems(state)
    everything = dict(state, **{m: dict.fromkeys(state[m], word) for m, word in REVEALED.items()})
    for save, name, hang_up in ((state, "a new save", True), (everything, "a full save", False)):
        report = visit(chrome, save, hang_up)
        if report is None:
            problems.append(f"{name}: no pet on the page within {headless.TIMEOUT_S}s")
            continue
        problems += [f"{name}: {p}" for p in report["problems"]]
        if hang_up:
            problems += waiting_problems(report["waiting"])
    problems += [f"missing file {p}" for p in sorted(Habitat.missing)]
    for p in problems:
        print(f"pedia page: {p}")
    if not problems:
        print("pedia page ok")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
