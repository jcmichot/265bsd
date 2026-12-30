#!/bin/sh
# From the 265bsd root, compile the optimized standalone 0407 command.
set -eu
python3 nfs3/build.py nfs3/command.c nfs3/out/nfs
