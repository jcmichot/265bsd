#!/bin/sh
# Build in two clean trees, using independent temporary build directories.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
for n in 1 2; do
    mkdir "$work/$n"
    cp -R kernel-src ports pcc65 bin-src x80 bash rootfs contrib docs tools rebuild.sh "$work/$n/"
    (cd "$work/$n" && sh rebuild.sh)
done
cmp "$work/1/rebuilt.po" "$work/2/rebuilt.po"
python3 - "$work/1/rebuilt.po" "$work/2/rebuilt.po" <<'PY'
import hashlib,sys
from pathlib import Path
for name in sys.argv[1:]:
    print(hashlib.sha256(Path(name).read_bytes()).hexdigest(), name)
PY
