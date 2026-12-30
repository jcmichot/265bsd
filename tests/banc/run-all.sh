#!/bin/sh
# Each run boots a private image and uses read-only loopback servers.
set -eu
cd "$(dirname "$0")/.."
disk=${IMAGE:-265bsd-02739.po}
ref=${REFERENCE:-265bsd-02738.po}
out=${RESULTS:-tests/release39/network}
mkdir -p "$out"
export DEPS=${DEPS:-"$PWD/../deps"}

job=${1:-all}
case "$job" in
  all)
    if [ -f "$ref" ]; then
        sh banc/run-all.sh reference
    elif [ ! -f "$out/base.csv" ]; then
        # The previous release need not be bundled with the new one.
        cp banc/base.csv "$out/base.csv"
    fi
    for part in mounted direct extra editor compat brk large smb256 nfs256 mounted2m brk2m rsync rsync2m; do
        sh banc/run-all.sh "$part"
    done
    python3 banc/report.py "$out"
    python3 tests/release39/network/verify.py "$out" "$disk"
    exit 0 ;;
  reference) stem=base ;;
  mounted|direct|extra|editor|brk|large|smb256|nfs256|mounted2m|brk2m|compat|rsync|rsync2m) stem=$job ;;
  *) echo "Unknown network test $job" >&2; exit 2 ;;
esac
log="$out/$stem.log"
csv="$out/$stem.csv"
echo "$job -> $log"
exec >"$log" 2>&1
case "$job" in
  reference) python3 banc/run.py "$ref" --release 0.27.38 --mode baseline --csv "$csv" ;;
  mounted) python3 banc/run.py "$disk" --csv "$csv" ;;
  mounted2m) python3 banc/run.py "$disk" --banks 31 --csv "$csv" ;;
  direct) python3 banc/run.py "$disk" --mode baseline --csv "$csv" ;;
  extra|editor) TRACE=1 python3 banc/run.py "$disk" --plan "banc/$job.json" ;;
  smb256) python3 banc/run.py "$disk" --large --plan net3/window.json --csv "$csv" ;;
  nfs256) python3 banc/run.py "$disk" --large --plan nfs3/window.json --csv "$csv" ;;
  large) python3 banc/run.py "$disk" --large --plan banc/large.json --csv "$csv" ;;
  compat) TRACE=1 python3 banc/run.py "$disk" --plan tests/release39/network/compat.json ;;
  rsync) BANKS=1 python3 tests/release39/network/rsync.py "$disk" ;;
  rsync2m) BANKS=31 python3 tests/release39/network/rsync.py "$disk" ;;
  brk) TRACE=1 python3 banc/brk/test.py "$disk" ;;
  brk2m) TRACE=1 python3 banc/brk/test.py "$disk" --banks 31 ;;
esac
