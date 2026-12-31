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
python3 tools/release44.py rebuilt.po
python3 tools/fsck.py rebuilt.po
python3 tests/release-check.py rebuilt.po 0.27.47
python3 tests/release44/profile.py rebuilt.po
python3 tests/release44/content.py rebuilt.po
python3 tools/reference48.py network
python3 lazy/build.py --smb-ctrl
mv demand.po 265bsd-x80-net.po
python3 lazy/build.py --multijob
python3 tools/reference48.py final
python3 tools/fsck.py rebuilt.po
python3 tests/release-check.py rebuilt.po 0.27.48
mv rebuilt.po 265bsd-02748.po
python3 lazy/check.py
python3 lazy/bgfix.py
python3 lazy/netcd.py bg.po netcd.po
python3 tools/reference49.py
python3 tools/fsck.py rebuilt.po
python3 tests/release-check.py rebuilt.po 0.27.49
# The network builder checks the exact digest before applying overlays.
cp rebuilt.po 265bsd-02749.po
