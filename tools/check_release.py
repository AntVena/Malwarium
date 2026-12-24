#!/usr/bin/env python3
"""Two questions about a release, each asked where the answer still matters.

    tools/check_release.py <main> <release>
        May this commit land? (release-merge.yml, before it moves main.) Refused when its
        firmware version isn't above main's, when its subject names another version, or when
        it changes the web bundle without raising that version, or lowers it. A device
        installs only what beats what it runs, so any of them would publish and reach nobody.

    tools/check_release.py --live <manifest-url>
        Should this build deploy? (publish.yml, once it holds the deploy slot.) Prints
        deploy=false when the site already serves something newer: builds overlap, so an
        older release's can finish last and would put its own version back.
"""
import json
import subprocess
import sys
import urllib.request

import versions

# In web/ but not in the bundle (tools/make_web_tar.py).
NOT_BUNDLED = ("web/README.md", "web/VERSION", "web/fixtures/")


def git(*args):
    return subprocess.run(["git", *args], capture_output=True, text=True, check=True,
                          cwd=versions.REPO).stdout


def refusals(main, release):
    """Why `release` can't land on `main`."""
    def at(ref):
        return (versions.firmware_in(git("show", f"{ref}:{versions.FIRMWARE}")),
                versions.web_in(git("show", f"{ref}:{versions.WEB}")))
    (fw_was, web_was), (fw, web) = at(main), at(release)
    subject = git("log", "-1", "--format=%s", release).strip()
    if fw <= fw_was:
        yield (f"firmware {versions.show(fw)} is taken: main is at {versions.show(fw_was)}. "
               "Merge main, take the next number and push a new release commit")
    if not subject.startswith(f"release v{versions.show(fw)}:"):
        yield f"the subject is '{subject}', but the commit is {versions.show(fw)}"
    changed = [f for f in git("diff", "--name-only", main, release, "--", "web").split("\n")
               if f and not f.startswith(NOT_BUNDLED)]
    if changed and web <= web_was:
        yield (f"the web bundle changed ({changed[0]}) but is still {versions.show(web)}, "
               f"and main's is {versions.show(web_was)}")
    elif web < web_was:
        yield f"the web version went back, {versions.show(web_was)} to {versions.show(web)}"


def live_is_newer(url):
    """Whether what `url` serves beats this tree. A site that can't be read holds nothing
    worth protecting."""
    try:
        with urllib.request.urlopen(f"{url}?for={versions.show(versions.firmware())}",
                                    timeout=20) as reply:
            live = {row["id"]: row["code"] for row in json.load(reply)["artifacts"]}
    except (OSError, ValueError, KeyError, TypeError) as why:
        print(f"no manifest to compare with ({why})", file=sys.stderr)
        return False
    return live.get("firmware", 0) > versions.pack(versions.firmware())


def main(args):
    if len(args) != 2:
        sys.exit(__doc__)
    if args[0] == "--live":
        print(f"deploy={'false' if live_is_newer(args[1]) else 'true'}")
        return 0
    problems = list(refusals(*args))
    for p in problems:
        print(f"::error::{p}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
