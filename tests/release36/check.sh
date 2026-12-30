#!/bin/sh
# Run from the extracted project root. Private emulated disks only.
set -eu
deps=$1
image=265bsd-02736.po
python3 tools/fsck.py "$image"
python3 tests/release-check.py "$image" 0.27.36
python3 tests/release36/profile.py "$image"
for banks in 1 31; do
    node logo/src/boot-check.cjs . "$deps" "$image" logo/assets/LOGO.DHR "$banks"
    python3 tests/llvm12/smoke.py "$image" "$banks" "$deps"
done
LAUNCHER=boot/START.PO node logo/src/boot-check.cjs . "$deps" "$image" logo/assets/LOGO.DHR 1
