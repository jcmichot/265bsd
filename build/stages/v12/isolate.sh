#!/bin/sh
# A/B controls on identical disk geometry. Only one kernel region changes.
set -eu
image=$(mktemp -d)
trap 'rm -rf "$image"' EXIT
python3 - "$image" <<'PY'
from pathlib import Path
import sys
original=Path("v11/V7-02739-WIP11.po").read_bytes()
current=Path("v12/V7-02739-WIP12.po").read_bytes()
base=1026*512-4096
for name,start,end in [('reserve',0x564b,0x5694),('cache',0x4b68,0x4b76)]:
    disk=bytearray(current)
    disk[base+start:base+end]=original[base+start:base+end]
    (Path(sys.argv[1])/(name+'.po')).write_bytes(disk)
PY
measure() {
    stem=v12/log/control-$1-$2
    LOCAL_COPY=1 python3 v12/run.py "$image/$1.po" --banks "$2" --deps "$DEPS" \
      --plan "v12/log/final-$2-locw.json" --csv "$stem.csv" >"$stem.log" 2>&1
}
measure reserve 1 &
job=$!
measure cache 31
wait "$job"
