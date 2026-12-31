#!/bin/sh
# Rebuild the baseline in private storage and verify each network stage.
set -eu
cd "$(dirname "$0")"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
python3 build/prepare.py "$stage"
(
    cd "$stage"
    sh build-reference.sh
    python3 lazy/perf.py
    cp perf.po 265bsd-netperf.po
    python3 lazy/fast4.py
    python3 tools/fsck.py fast.po
    python3 tools/reference50.py
    python3 tools/fsck.py reference.po
    python3 tests/release-check.py reference.po 0.27.50
)
cp "$stage/reference.po" rebuilt.po
cmp rebuilt.po 265bsd-02750.po
