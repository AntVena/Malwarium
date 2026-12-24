#!/usr/bin/env bash
# The golden walks that drifted (test/test_native/test_golden_walks.cpp).
#
#   ./tools/golden_walks.sh            # name each one and the first step that moved
#   ./tools/golden_walks.sh --record   # accept them: rewrite those walks' recordings
#
# A walk that drifts is the gate doing its job, so the first question is whether the change
# MEANT to alter that step. If not, it is a bug to fix. Only if it did (a new screen, new
# wording, a behaviour change) is it recorded, and the commit says why. A walk that holds
# is never rewritten, and the gates, run next, hold the new recording.
set -euo pipefail
cd "$(dirname "$0")/.."

case "${1:-}" in
    "") record= ;;
    --record) record="$PWD/test/test_native" ;;
    *) echo "usage: $0 [--record]" >&2; exit 2 ;;
esac

cmake -S . -B build >/dev/null
cmake --build build --target mal_tests -j 4 >/dev/null
# Another gate failing is the gates' business, not this script's. A suite that died before
# its own last line says nothing about the walks.
out="$(env ${record:+MAL_GOLDEN_WRITE="$record"} ./build/mal_tests 2>&1 || true)"
if ! grep -qE "^(OK|FAILED):" <<<"$(tail -1 <<<"$out")"; then
    echo "the suite did not finish:" >&2; tail -5 <<<"$out" >&2; exit 1
fi
if ! grep -A1 "golden walk '" <<<"$out"; then
    echo "no walk drifted"
elif [ -n "$record" ]; then
    echo "recorded; run the gates to hold them"
else
    echo "nothing recorded. Meant to change these steps? Then: $0 --record"
fi
