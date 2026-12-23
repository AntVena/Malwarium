#!/usr/bin/env bash
# Records again the golden walks that drifted (test/test_native/test_golden_walks.cpp).
#
# Run it when the gates fail a walk and the change MEANT to alter what that walk shows: a
# new screen, new wording, a behaviour change. It names each walk that drifted and the
# first step that moved, and rewrites only those walks' test/test_native/golden_<walk>.h.
# With no drift it writes nothing. The gates, run next, hold the new recording.
#
# A refactor that means to change nothing never needs this: a walk that drifts is the
# gate doing its job.
set -euo pipefail
cd "$(dirname "$0")/.."

cmake -S . -B build >/dev/null
cmake --build build --target mal_tests -j"$(nproc)" >/dev/null
# Another gate failing is the gates' business, not this script's.
out="$(MAL_GOLDEN_WRITE="$PWD/test/test_native" ./build/mal_tests || true)"
if drift="$(grep -A1 "golden walk '" <<<"$out")"; then
    echo "$drift"
    echo "recorded again; run the gates to hold them"
else
    echo "no walk drifted; nothing recorded"
fi
