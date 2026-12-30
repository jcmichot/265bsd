#!/bin/sh
set -eu
sh v12/matrix.sh
sh v12/extras.sh
sh v12/boundary.sh
sh v12/checksum.sh
sh v12/isolate.sh
python3 v12/verify.py
