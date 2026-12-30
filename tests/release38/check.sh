#!/bin/sh
# Run from the extracted project root. Private emulated disks only.
set -eu
export NODE_OPTIONS=--max-old-space-size=100
deps=$1
image=265bsd-02738.po
python3 tools/fsck.py "$image"
python3 tests/release-check.py "$image" 0.27.38
python3 tests/release38/profile.py "$image"
python3 tests/release38/content.py "$image"
for banks in 1 31; do
    node logo/src/boot-check.cjs . "$deps" "$image" logo/assets/LOGO.DHR "$banks"
    python3 tests/llvm12/smoke.py "$image" "$banks" "$deps"
done
LAUNCHER=boot/START.PO node logo/src/boot-check.cjs . "$deps" "$image" logo/assets/LOGO.DHR 1
sh tests/release38/editors.sh "$deps"
