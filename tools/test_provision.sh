#!/usr/bin/env bash
# test_provision.sh: stage a card with provision.sh and with its Windows twin
# (provision.ps1), and fail unless each leaves exactly the bundle an update would write
# (make_web_tar.py). A directory stands in for the card.
#
#   ./tools/test_provision.sh            no PowerShell here skips the twin and says so
#   ./tools/test_provision.sh --require  no PowerShell fails (CI)
set -euo pipefail
cd "$(dirname "$0")/.."

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/want/web" "$work/sh" "$work/ps1"

./tools/provision.sh sd --dest "$work/sh"
python3 tools/make_web_tar.py web "$work/web.tar"
tar -xf "$work/web.tar" -C "$work/want/web"
diff -r "$work/want" "$work/sh"

if ! command -v pwsh >/dev/null; then
    echo "provision.ps1: skipped, no PowerShell here"
    [ "${1:-}" != --require ]
    exit
fi
# What only Windows has: a `python` launcher and the volume query.
pwsh -NoProfile -Command "
    function python { python3 @args }
    function Get-Volume { }
    ./tools/provision.ps1 sd -Dest '$work/ps1'"
diff -r "$work/want" "$work/ps1"
echo "both scripts stage the same card"
