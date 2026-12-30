#!/bin/sh
# Mixed LLVM-MOS/cc65 kernel. Always use a fresh work tree.
set -eu
export TIMER=2 SCANMASK=254 BLOCKS=65535
sed -n '1,12p' base.sh | sh -e
cp -R out ref
sh w/link.sh
sed -n '19,$p' base.sh | sed '$ d' | sh -e
sh native/build.sh
python3 image.py
