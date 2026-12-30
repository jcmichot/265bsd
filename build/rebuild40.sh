#!/bin/sh
# Replay every integration stage against the immutable hybrid foundation.
set -eu
cd "$(dirname "$0")"
export PYTHONDONTWRITEBYTECODE=1
python3 netbase/build.py 265bsd-02739.po
sha256sum -c netbase/SHA256.txt
mkdir -p v3/out v4/out
python3 v3/build.py
for stage in 4 5 6 7 8 9 10 11 12; do
    mkdir -p "v$stage/out"
    python3 "v$stage/make.py"
done
sha256sum -c v12/SHA256.txt
python3 tools/release40.py rebuilt.po
python3 tools/fsck.py rebuilt.po
python3 tests/release-check.py rebuilt.po 0.27.40
python3 tests/release40/profile.py rebuilt.po
python3 tests/release40/content.py rebuilt.po
cmp rebuilt.po 265bsd-02740.po
echo 'PASS 0.27.40 identical image'
