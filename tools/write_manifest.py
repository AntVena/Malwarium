#!/usr/bin/env python3
"""Write dist/manifest.json: the two artifacts a device can download, with the sizes and
digests of the files beside it (src/core/net/update_manifest.h is the reader).

    tools/write_manifest.py <base-url> <dist-dir>

<base-url> is where the DEVICE will reach <dist-dir>: a laptop's LAN address, not localhost.
"""
import hashlib
import json
import sys
from pathlib import Path

import versions


def row(what, version, file, base):
    if not file.is_file():
        sys.exit(f"error: {file} is not built, so there is nothing to publish as {what}")
    data = file.read_bytes()
    return {"id": what, "version": versions.show(version), "code": versions.pack(version),
            "url": f"{base}/{file.name}", "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest()}


def main():
    if len(sys.argv) != 3 or not sys.argv[1]:
        sys.exit("usage: write_manifest.py <base-url> <dist-dir>, e.g. http://192.168.1.50:8000 dist")
    base, dist = sys.argv[1].rstrip("/"), Path(sys.argv[2])
    fw, web = versions.firmware(), versions.web()
    rows = [row("firmware", fw, dist / f"mal-{versions.show(fw)}.bin", base),
            row("web", web, dist / f"web-{versions.show(web)}.tar", base)]
    (dist / "manifest.json").write_text(json.dumps({"artifacts": rows}, indent=1) + "\n")


if __name__ == "__main__":
    main()
