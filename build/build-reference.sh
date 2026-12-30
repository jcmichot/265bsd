#!/bin/sh
# Build the RAMWorks stages from the immutable hybrid 0.27.40 disk.
set -eu
cd "$(dirname "$0")"
export PYTHONDONTWRITEBYTECODE=1
sh rebuild40.sh
python3 tmp3/build.py
python3 tmp4/build.py
python3 tmp5/build.py
sha256sum -c tmp5/SHA256.txt
python3 tools/release43.py rebuilt.po
python3 tools/fsck.py rebuilt.po
python3 tests/release-check.py rebuilt.po 0.27.43
python3 tests/release43/profile.py rebuilt.po
python3 tests/release43/content.py rebuilt.po
if [ -f 265bsd-02743.po ]; then
    cmp rebuilt.po 265bsd-02743.po
    echo 'PASS 0.27.43 identical image'
fi
