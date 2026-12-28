#!/usr/bin/env python3
"""break_rules.py: break each rule in a file on purpose and see whether a test notices.

A rule nothing notices is untested, or changes nothing and can go. Finding out which is the
reader's job (docs/MAINTENANCE.md, *The three code readers*).

  python3 tools/break_rules.py src/core/net/pvp_link.cpp ...    every rule in those files
  python3 tools/break_rules.py --since HEAD~1                   the rules on lines changed since
  python3 tools/break_rules.py --only pvp_link.cpp:12 <file>
  python3 tools/break_rules.py --show <file>                    name the rules, break nothing

Each statement is removed, each side of an && or || is dropped, and each comparison is moved
by one. The breaking happens on copies of the tree under build/break_rules, so the working
tree can be edited once the copies have passed untouched. Every rule meets the whole suite,
stopping at the first gate that fails: a broken radio rule may only show on a screen.

--todo FILE keeps a list between runs, which is how .github/workflows/rules.yml files what a
release left untested. An open entry is tried again and leaves once a test notices it or its
line goes; a ticked one was looked at and is left alone.
"""
import argparse
import collections
import concurrent.futures
import fcntl
import pathlib
import queue
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
# Pictures, judged by eye: a test that a backdrop still has its bubbles would only repeat the code.
# Name one of these files to break it anyway.
ART = "src/core/render/scenes/"
COPIES = ROOT / "build" / "break_rules"
HANG_SECONDS = 30

Rule = collections.namedtuple("Rule", "label file line before after")

STATEMENT = re.compile(r"(\+\+|--)?[a-z][\w.\->()\[\]]*\s*(=|\(|\+\+|--|\+=|&=|\||;)"
                       r"|if \(.*\) .*;|std::")
DECLARATION = re.compile(r"(const|return|int|char|auto|bool)\b")
SIDE = r"(?!\()[^&|()?;]*(\([^()]*\))?[^&|()?;]*(?=\)| &&| \|\||;)"
CONDITION = re.compile(rf" && {SIDE}| \|\| {SIDE}")
COMPARISONS = ((" == ", " != "), (" < ", " <= "), (" > ", " >= "), (" <= ", " < "),
               (" >= ", " > "))


def code(line):
    return re.sub(r"//.*", "", line)


def breaks(line, starts_statement):
    """Every way to break one line."""
    text = code(line)
    bare = text.strip()
    if not bare or bare.startswith(
            ("#", "static_assert", "using", "namespace", "*", "va_end")):
        return
    if (starts_statement and line.startswith("    ") and bare.endswith(";")
            and STATEMENT.match(bare) and not DECLARATION.match(bare)
            and bare.count("(") == bare.count(")")):
        yield ""
    for m in CONDITION.finditer(text):
        yield line[:m.start()] + line[m.end():]
    if "for (" not in text and "template" not in text:
        for old, new in COMPARISONS:
            at = text.find(old)
            if at >= 0:
                yield line[:at] + new + line[at + len(old):]


def rules_in(path):
    lines = (ROOT / path).read_text().split("\n")
    stem, n = pathlib.Path(path).name, 0
    for i, line in enumerate(lines):
        previous = code(lines[i - 1]).strip() if i else ""
        for after in breaks(line, previous == "" or previous[-1] in "{};:"):
            n += 1
            yield Rule(f"{stem}:{n}", path, i, line, after)


def make_copy(index):
    """A built copy of the working tree, and whether its suite passes untouched."""
    copy = COPIES / str(index)
    copy.mkdir(parents=True, exist_ok=True)
    listed = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=ROOT,
                            capture_output=True, text=True, check=True).stdout
    wanted = {f for f in listed.split("\0") if f and (ROOT / f).is_file()}
    wanted |= {str(p.relative_to(ROOT)) for p in (ROOT / "src/generated").rglob("*")
               if p.is_file()}
    for old in [p for d in ("src", "test", "include") for p in (copy / d).rglob("*")]:
        if old.is_file() and str(old.relative_to(copy)) not in wanted:
            old.unlink()
    for name in wanted:
        source, target = ROOT / name, copy / name
        # An unchanged file keeps its time, so only what moved is compiled again.
        if target.is_file() and target.read_bytes() == source.read_bytes():
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(source, target)
    subprocess.run(["cmake", "-S", ".", "-B", "build"], cwd=copy, capture_output=True, check=True)
    return copy, verdict(copy) == ("missed", "")


def verdict(copy):
    """What the build and the suite make of `copy`: (outcome, the gate that caught it)."""
    build = subprocess.run(["cmake", "--build", "build", "--target", "mal_tests", "-j2"],
                           cwd=copy, capture_output=True, text=True)
    if build.returncode:
        return "nobuild", ""
    try:
        run = subprocess.run(["./build/mal_tests", "--stop"], cwd=copy, capture_output=True,
                             text=True, errors="replace", timeout=HANG_SECONDS)
    except subprocess.TimeoutExpired:
        return "hang", ""
    if run.returncode == 0:
        return "missed", ""
    gate = re.search(r"FAILED GATE (\w+)", run.stdout)
    return "caught", gate.group(1) if gate else "crashed"


def try_rule(copies, rule):
    copy = copies.get()
    path = copy / rule.file
    whole = path.read_text()
    lines = whole.split("\n")
    lines[rule.line] = rule.after
    try:
        path.write_text("\n".join(lines))
        return verdict(copy)
    finally:
        path.write_text(whole)
        copies.put(copy)


def new_lines(diff):
    """{file: the line indexes a -U0 diff adds or rewrites}. Not one that only
    moved, even into another file, or whose comment is all that changed."""
    removed = collections.Counter(code(line[1:]).strip() for line in diff.split("\n")
                                  if line.startswith("-") and not line.startswith("--- "))
    new, path, at = {}, None, 0
    for line in diff.split("\n"):
        hunk = re.match(r"@@ -\S+ \+(\d+)", line)
        if line.startswith("+++ "):
            path = line[6:] if line.endswith((".cpp", ".h")) else None
        elif hunk:
            at = int(hunk.group(1)) - 1
        elif line.startswith("+") and path:
            text = code(line[1:]).strip()
            if removed[text] > 0:
                removed[text] -= 1
            else:
                new.setdefault(path, set()).add(at)
            at += 1
    return new


def changed_lines(since):
    """new_lines since a commit, for the engine's sources."""
    return new_lines(subprocess.run(["git", "diff", "-U0", since, "--", "src/core"], cwd=ROOT,
                                    capture_output=True, text=True, check=True).stdout)


ENTRY = re.compile(r"- \[([ x])\] `(.*?)`: `(.*)` -> `(.*)`$")
CHECKED = re.compile(r"<!-- checked: (\w+) -->")


def key(rule):
    return rule.file, rule.before.strip(), rule.after.strip()


def read_todo(text):
    """(open entries, settled entries) of a list, each a set of rule keys."""
    entries = [m for m in map(ENTRY.match, text.split("\n")) if m]
    return ({m.group(2, 3, 4) for m in entries if m.group(1) == " "},
            {m.group(2, 3, 4) for m in entries if m.group(1) == "x"})


def write_todo(missed, settled, commit):
    entries = sorted([(*k, " ") for k in missed] + [(*k, "x") for k in settled])
    return "\n".join([
        f"<!-- checked: {commit} -->",
        "Each line below can be broken as shown and every test still passes. Give it a test, or"
        " delete it if breaking it changes nothing. Tick one that is right as it is. The rest"
        " leave the list by themselves once a test notices them (`tools/break_rules.py`).",
        "",
        *(f"- [{tick}] `{f}`: `{before}` -> `{after}`" for f, before, after, tick in entries),
    ]) + "\n"


def run_rules(rules, count):
    """Breaks every rule on `count` copies and returns the ones no test noticed, or None when
    the untouched tree fails."""
    copies = queue.Queue()
    outcomes, missed = collections.Counter(), []
    with concurrent.futures.ThreadPoolExecutor(count) as pool:
        for copy, clean in pool.map(make_copy, range(count)):
            if not clean:
                print("the untouched tree fails its own suite; fix that first")
                return None
            copies.put(copy)
        print(f"{len(rules)} rules on {count} copies; the working tree is free", flush=True)
        jobs = {pool.submit(try_rule, copies, r): r for r in rules}
        for job in concurrent.futures.as_completed(jobs):
            outcome, gate = job.result()
            outcomes[outcome] += 1
            if outcome == "missed":
                missed.append(jobs[job])
            print(f"{outcome:8} {jobs[job].label} {gate}", flush=True)
    print("\n" + ", ".join(f"{n} {what}" for what, n in outcomes.most_common()))
    return sorted(missed, key=lambda r: (r.file, r.line))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("files", nargs="*")
    ap.add_argument("--since", metavar="COMMIT")
    ap.add_argument("--todo", type=pathlib.Path, metavar="FILE")
    ap.add_argument("--only", metavar="LABELS", help="comma separated")
    ap.add_argument("--show", action="store_true")
    ap.add_argument("--copies", type=int, default=3)
    a = ap.parse_args()

    todo = a.todo.read_text() if a.todo and a.todo.exists() else ""
    still_open, settled = read_todo(todo)
    checked = CHECKED.search(todo)
    # The list remembers where it got to, so a release whose run was dropped is not skipped.
    since = checked.group(1) if checked and a.since else a.since
    changed = changed_lines(since) if since else {}

    rules, live = [], set()
    for f in sorted({*a.files, *changed, *(k[0] for k in still_open | settled)}):
        if not (ROOT / f).is_file() or (f.startswith(ART) and f not in a.files):
            continue
        for r in rules_in(f):
            live.add(key(r))
            asked = f in a.files or r.line in changed.get(f, ()) or key(r) in still_open
            if asked and key(r) not in settled:
                rules.append(r)
    if a.only:
        rules = [r for r in rules if r.label in a.only.split(",")]
    if a.show:
        for r in rules:
            print(f"{r.label}  {r.before.strip()}  =>  {r.after.strip()}")
        return 0

    COPIES.mkdir(parents=True, exist_ok=True)
    with open(COPIES / "lock", "w") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            print("another run is using the copies; wait for it")
            return 1
        missed = run_rules(rules, a.copies) if rules else []
    if missed is None:
        return 1
    for r in missed:
        print(f"{r.label} ({r.file}:{r.line + 1})\n  - {r.before.strip()}\n"
              f"  + {r.after.strip()}")
    if a.todo:
        head = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True,
                              text=True, check=True).stdout.strip()
        a.todo.write_text(write_todo({key(r) for r in missed}, settled & live, head))
    return 0


if __name__ == "__main__":
    sys.exit(main())
