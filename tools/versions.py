#!/usr/bin/env python3
"""The two published versions, read and moved in one place: the firmware's
(include/version.h) and the web bundle's (web/VERSION).

    tools/versions.py firmware           print it, as 0.118.4
    tools/versions.py web
    tools/versions.py bump both          the everyday release: a fix on each
    tools/versions.py bump fix|feature|major|web     (patch and minor answer too)

Which part a release moves is decided in include/version.h, WHICH NUMBER A RELEASE MOVES.
"""
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
FIRMWARE = "include/version.h"
WEB = "web/VERSION"
PARTS = {"major": 0, "feature": 1, "minor": 1, "fix": 2, "patch": 2}


def pack(version):
    """include/version.h's packVersion: the number a device compares."""
    major, minor, patch = version
    if not (minor < 1000 and patch < 1000):
        sys.exit(f"error: {show(version)} has a part past 999; move the one above it")
    return major * 1_000_000 + minor * 1000 + patch


def show(version):
    return ".".join(map(str, version))


def firmware_in(text):
    """The version a copy of include/version.h names."""
    return tuple(int(re.search(rf"^#\s*define FW_VERSION_{part} +(\d+)$", text, re.M)[1])
                 for part in ("MAJOR", "MINOR", "PATCH"))


def web_in(text):
    """The version a copy of web/VERSION names, whose code has to be the same one packed."""
    version = tuple(map(int, re.search(r"^version=(\d+)\.(\d+)\.(\d+)$", text, re.M).groups()))
    code = int(re.search(r"^code=(\d+)$", text, re.M)[1])
    if code != pack(version):
        sys.exit(f"error: {WEB} says {show(version)} but code {code}, not {pack(version)}")
    return version


def firmware():
    return firmware_in((REPO / FIRMWARE).read_text(encoding="utf-8"))


def web():
    return web_in((REPO / WEB).read_text(encoding="utf-8"))


def raised(version, part):
    i = PARTS[part]
    up = version[:i] + (version[i] + 1,) + (0,) * (2 - i)
    pack(up)
    return up


def write(path, pairs):
    file = REPO / path
    text = file.read_text(encoding="utf-8")
    for pattern, line in pairs:
        text = re.sub(pattern, line, text, flags=re.M)
    file.write_text(text, encoding="utf-8")


def bump_firmware(part):
    was, now = firmware(), raised(firmware(), part)
    write(FIRMWARE, [(rf"^(#define FW_VERSION_{name}) +\d+$", rf"\g<1> {n}")
                     for name, n in zip(("MAJOR", "MINOR", "PATCH"), now)])
    print(f"firmware  {show(was)} -> {show(now)}  {FIRMWARE}")


def bump_web(part):
    was, now = web(), raised(web(), part)
    write(WEB, [(r"^code=.*$", f"code={pack(now)}"), (r"^version=.*$", f"version={show(now)}")])
    print(f"web       {show(was)} -> {show(now)}  {WEB}")


def main(args):
    if args == ["firmware"]:
        print(show(firmware()))
    elif args == ["web"]:
        print(show(web()))
    elif args == ["bump", "web"]:
        bump_web("fix")
    elif args == ["bump", "both"]:
        bump_firmware("fix")
        bump_web("fix")
    elif len(args) == 2 and args[0] == "bump" and args[1] in PARTS:
        bump_firmware(args[1])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
