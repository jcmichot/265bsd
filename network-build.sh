#!/bin/sh
# Use the release's isolated reconstruction, including generated C sources.
set -eu
cd "$(dirname "$0")"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
python3 build/prepare.py "$stage"
(
    cd "$stage"
    sh build-reference.sh
    python3 lazy/perf.py
    python3 tools/fsck.py perf.po
    cp perf.po 265bsd-netperf.po
    python3 lazy/flow.py "$@"
    python3 tools/fsck.py flow.po
    if [ "$#" = 0 ]; then
        python3 lazy/stream3.py
        python3 tools/fsck.py stream.po
        python3 lazy/fast4.py
        python3 tools/fsck.py fast.po
        python3 tools/reference50.py
        cmp reference.po 265bsd-02750.po
        python3 lazy/calls.py > sites.lua
    fi
)
cp "$stage/perf.po" 265bsd-netperf.po
if [ "${1:-}" = --ram-prefetch ]; then
    cp "$stage/flow.po" 265bsd-netperf2-ram.po
else
    cp "$stage/flow.po" 265bsd-netperf2.po
    cp "$stage/stream.po" 265bsd-netperf3.po
    cp "$stage/reference.po" rebuilt.po
fi
