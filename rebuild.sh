#!/bin/sh
# Replay the historical build in a private directory. Only rebuilt.po is exported.
set -eu
cd "$(dirname "$0")"
stage=$(mktemp -d "${TMPDIR:-/tmp}/bsd65.XXXXXXXX")
trap 'rm -rf "$stage"' EXIT
python3 build/prepare.py "$stage"
sh "$stage/build-reference.sh"
cp "$stage/rebuilt.po" rebuilt.po
