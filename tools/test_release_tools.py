#!/usr/bin/env python3
"""The release tools' rules. On a throwaway repository: which commits may land
(check_release.py), which builds may deploy, and how a version moves (versions.py). On this
one: what goes in the web bundle (make_web_tar.py) and what the manifest says of it
(write_manifest.py)."""
import contextlib
import hashlib
import io
import json
import os
import shutil
import subprocess
import tarfile
import tempfile
import threading
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

import check_release
import make_web_tar
import versions
import write_manifest


class Releases(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        real, versions.REPO = versions.REPO, Path(self.dir.name)
        self.addCleanup(setattr, versions, "REPO", real)
        for d in ("include", "web/fixtures"):
            (versions.REPO / d).mkdir(parents=True)
        self.put(versions.FIRMWARE, "#define FW_VERSION_MAJOR 0\n#define FW_VERSION_MINOR 9\n"
                                    "#define FW_VERSION_PATCH 41\n")
        self.put(versions.WEB, "code=2007\nversion=0.2.7\n")
        self.put("web/app.js", "1")
        self.git("init", "-q", "-b", "main")
        self.commit("release v0.9.41: here")

    def put(self, path, text):
        (versions.REPO / path).write_text(text)

    def git(self, *args):
        subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", *args],
                       cwd=versions.REPO, check=True, capture_output=True)

    def commit(self, subject):
        self.git("add", "-A")
        self.git("commit", "-q", "--allow-empty", "--no-gpg-sign", "-m", subject)

    def bump(self, what):
        with contextlib.redirect_stdout(io.StringIO()):
            versions.main(["bump", what])

    def refused(self):
        return " / ".join(check_release.refusals("HEAD~1", "HEAD"))

    def test_an_everyday_release_lands(self):
        self.bump("both")
        self.put("web/app.js", "2")
        self.commit("release v0.9.42: more")
        self.assertEqual(self.refused(), "")

    def test_a_number_main_has_is_refused(self):
        self.commit("release v0.9.41: again")
        self.assertIn("0.9.41 is taken", self.refused())

    def test_a_subject_names_its_own_version(self):
        self.bump("fix")
        self.commit("release v0.9.420: more")
        self.assertIn("the commit is 0.9.42", self.refused())

    def test_a_changed_bundle_moves_its_version(self):
        self.bump("fix")
        self.put("web/fixtures/sample.js", "never served")
        self.commit("release v0.9.42: more")
        self.assertEqual(self.refused(), "")
        self.bump("fix")
        self.put("web/app.js", "2")
        self.commit("release v0.9.43: more")
        self.assertIn("web/app.js", self.refused())

    def test_the_web_version_never_goes_back(self):
        self.bump("fix")
        self.put(versions.WEB, "code=2006\nversion=0.2.6\n")
        self.commit("release v0.9.42: more")
        self.assertIn("went back", self.refused())

    def test_a_bump_moves_one_part_and_clears_the_rest(self):
        self.bump("feature")
        self.assertEqual((versions.firmware(), versions.web()), ((0, 10, 0), (0, 2, 7)))
        self.bump("web")
        self.assertEqual((versions.firmware(), versions.web()), ((0, 10, 0), (0, 2, 8)))
        self.bump("major")
        self.assertEqual(versions.firmware(), (1, 0, 0))
        with self.assertRaises(SystemExit):
            versions.raised((0, 9, 999), "fix")

    def test_a_bundle_code_is_its_version(self):
        with self.assertRaises(SystemExit):
            versions.web_in("code=2008\nversion=0.2.7\n")

    def test_an_older_build_does_not_replace_a_newer_site(self):
        served = {"body": b""}

        class Site(BaseHTTPRequestHandler):
            def do_GET(self):
                self.send_response(200)
                self.end_headers()
                self.wfile.write(served["body"])

            def log_message(self, *_):
                pass

        site = HTTPServer(("127.0.0.1", 0), Site)
        self.addCleanup(site.server_close)
        self.addCleanup(site.shutdown)
        threading.Thread(target=site.serve_forever, daemon=True).start()
        url = f"http://127.0.0.1:{site.server_port}/manifest.json"
        for code, newer in ((9042, True), (9041, False), (9040, False)):
            served["body"] = json.dumps({"artifacts": [{"id": "firmware", "code": code}]}).encode()
            self.assertEqual(check_release.live_is_newer(url), newer)
        served["body"] = b"<html>"
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertFalse(check_release.live_is_newer(url))


class Bundle(unittest.TestCase):
    def setUp(self):
        dir = tempfile.TemporaryDirectory()
        self.addCleanup(dir.cleanup)
        self.dir = Path(dir.name)
        self.tar = self.dir / "web.tar"
        make_web_tar.build(str(versions.REPO / "web"), str(self.tar))

    def test_it_holds_every_file_the_landing_rule_counts(self):
        # The two lists are each other's complement: a file in neither would change on a
        # card without the version that offers it, or never reach one.
        tracked = subprocess.run(["git", "ls-files", "web"], cwd=versions.REPO, check=True,
                                 capture_output=True, text=True).stdout.split("\n")
        with tarfile.open(self.tar) as tar:
            held = {"web/" + e.name for e in tar if e.isfile()}
        held.discard(versions.WEB)   # aboard, but it IS the version
        self.assertEqual(held, {f for f in tracked
                                if f and not f.startswith(check_release.NOT_BUNDLED)})

    def test_the_same_files_make_the_same_bytes(self):
        # A plain tar records when each file was written, or when it was packed.
        with tarfile.open(self.tar) as tar:
            self.assertEqual({e.mtime for e in tar}, {make_web_tar.FIXED_MTIME})
        copy = self.dir / "web"
        shutil.copytree(versions.REPO / "web", copy)
        os.utime(copy / "index.html", (1, 1))
        again = self.dir / "again.tar"
        make_web_tar.build(str(copy), str(again))
        self.assertEqual(self.tar.read_bytes(), again.read_bytes())

    def test_the_manifest_describes_the_file(self):
        row = write_manifest.row("web", (0, 2, 7), self.tar, "http://h")
        data = self.tar.read_bytes()
        self.assertEqual((row["size"], row["sha256"], row["code"], row["url"]),
                         (len(data), hashlib.sha256(data).hexdigest(), 2007,
                          "http://h/web.tar"))


if __name__ == "__main__":
    unittest.main()
