#!/bin/sh
# Build the MAME launcher with the V7 extents of the shipped DHGR logo.
set -eu
cd "$(dirname "$0")/.."
sh tools/logo/src/assemble.sh
python3 tools/logo/install.py 265bsd-02744.po --launcher boot/START.PO
