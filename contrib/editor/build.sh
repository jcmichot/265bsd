#!/bin/sh
# The Debian toolchain remains the kernel default. The editor adapters
# were linked with a different cc65 toolchain and have strict size limits.
set -eu
# In the packaged tree, replay the ABI checks with the original include paths.
if [ -f "$(dirname "$0")/../../build/prepare.py" ]; then
    cd "$(dirname "$0")/../.."
    stage=$(mktemp -d)
    trap 'rm -rf "$stage"' EXIT
    python3 build/prepare.py "$stage"
    (cd "$stage" && sh editors/build.sh)
    exit 0
fi
for unit in ue3 nano vi2;do
    (
        cd "$unit"
        if [ -n "${EDITOR_CC65_HOME:-}" ]; then
            export CC65_HOME="$EDITOR_CC65_HOME"
            export PATH="$CC65_HOME/bin:$PATH"
            unset RELEASE_ABI
        else
            export RELEASE_ABI="../editors/abi/$unit.bin"
        fi
        python3 build.py
    )
done
sha256sum -c editors/sha256
