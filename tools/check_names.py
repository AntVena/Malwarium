#!/usr/bin/env python3
"""check_names.py: a name a guide or a comment cites is a name the code has.

A guide and a comment both send a reader somewhere by name: a constant, a `Type::member`, a
`call()`, a gate, a file. Code is renamed underneath them and nothing else notices, because
prose compiles whatever it says. A name that resolves to nothing often sits in a sentence
describing a design that has gone too, so read the whole sentence before changing the word.

What is checked:

  guides    every tracked .md: backticked names and paths, and relative links
  comments  the C++ sources: `kConstant`, `Type::member` and `call()`, backticked or not

A name resolves if it stands in tracked code outside a comment, a member if it stands in a
file that defines its type, and a path if some tracked file ends with it. Skipped: a
placeholder (anything holding `<`, `*`, `{` or `...`) and an ALL_CAPS id, which is the art
catalogue's or the build's.

Run: python3 tools/check_names.py [--repo DIR]
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

C_LIKE = (".h", ".cpp", ".c", ".ino")
CODE = C_LIKE + (".py", ".sh", ".ps1", ".js", ".html", ".css", ".yml", ".ini", ".txt", ".json",
                 ".csv", ".toml", ".yaml", "Makefile")

COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
WORD = re.compile(r"[A-Za-z_]\w*")
QUOTED = re.compile(r"`([^`\n]+)`")
LINK = re.compile(r"\]\(([^)#\s:]+)(?:#[^)]*)?\)")
PATH = re.compile(r"[\w./-]+\.(?:h|cpp|c|py|sh|ps1|js|md|yml|html|css|csv|ini)")
PLACEHOLDER = re.compile(r"[<*{]|\.\.\.")
MEMBER = r"\b[A-Z]\w*[a-z]\w*(?:::~?\w+)+"
# A name whose spelling says it belongs to the code. Backticks already say so in a guide, so
# more shapes count there than in a comment.
IN_COMMENT = re.compile(rf"\bk[A-Z]\w*|{MEMBER}|\b[a-z]\w*(?=\(\))")
IN_GUIDE = re.compile(rf"{IN_COMMENT.pattern}|\btest_\w+|\b[a-z]\w*[A-Z][a-z]\w*|\b[a-z]\w*_\b")
DEFINES = re.compile(r"\b(?:class|struct|namespace|enum(?: class)?)\s+(\w+)[^;(){}]*\{")

# Names this repo has no code for: a build's output, another project's API, the files a guide
# invents for its example.
ELSEWHERE = {
    "malwarium.js", "generated/assets.h", "assets.h",
    "initArduino", "cardType",
    "pirate_bayou/bosses.cpp", "pirate_bayou/shop.cpp",
    "ransomware/canine.h", "ransomware/ursine.h",
}


class Code:
    """What the tracked code says, with its comments left out so none can vouch for another."""

    def __init__(self, repo):
        self.files = subprocess.check_output(["git", "ls-files"], cwd=repo, text=True).split()
        self.words = set()
        self.members = {}   # type -> every word in the files that define it
        for f in self.files:
            self.words.update(WORD.findall(f))
            if not f.endswith(CODE):
                continue
            text = (repo / f).read_text(encoding="utf-8", errors="ignore")
            if f.endswith(C_LIKE):
                text = COMMENT.sub(" ", text)
            here = set(WORD.findall(text))
            self.words |= here
            for t in DEFINES.findall(text) if f.endswith(C_LIKE) else ():
                self.members.setdefault(t, set()).update(here)

    def has(self, name):
        if name in ELSEWHERE:
            return True
        parts = WORD.findall(name)
        return parts[0] in self.words and all(
            b in self.members.get(a, self.words) for a, b in zip(parts, parts[1:]))

    def has_path(self, path):
        path = "/" + path.removeprefix("./").lstrip("/")
        return path[1:] in ELSEWHERE or any(("/" + f).endswith(path) for f in self.files)


def in_guide(path, code):
    for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        for m in LINK.finditer(line):
            if not (path.parent / m[1]).exists():
                yield n, m[1]
        for m in QUOTED.finditer(line):
            text = m[1]
            if PLACEHOLDER.search(text):
                continue
            if PATH.fullmatch(text):
                if not (code.has_path(text) or (path.parent / text).exists()):
                    yield n, text
                continue
            for c in IN_GUIDE.finditer(text):
                if not code.has(c.group()):
                    yield n, c.group()


def in_comments(path, code):
    text = path.read_text(encoding="utf-8", errors="ignore")
    for m in COMMENT.finditer(text):
        for c in IN_COMMENT.finditer(m.group()):
            family = m.group()[c.end():c.end() + 1] in ("*", "<")
            if not family and not code.has(c.group()):
                yield text.count("\n", 0, m.start() + c.start()) + 1, c.group()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--repo", type=Path, default=Path(__file__).resolve().parent.parent)
    repo = ap.parse_args().repo

    code = Code(repo)
    bad = []
    for f in code.files:
        if f.endswith(".md") and "/vendor/" not in f:
            bad += [(f, *hit) for hit in in_guide(repo / f, code)]
        elif f.endswith(C_LIKE):
            bad += [(f, *hit) for hit in in_comments(repo / f, code)]
    for f, line, name in bad:
        print(f"  {f}:{line}  {name}")
    if bad:
        print(f"{len(bad)} cited name(s) the code does not have.")
        return 1
    print("names ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
