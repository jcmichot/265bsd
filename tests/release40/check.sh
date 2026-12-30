#!/bin/sh
# Execute the release disk with the same plans as the development matrix.
set -eu
image=265bsd-02740.po
dir=tests/release40/log
mkdir -p "$dir"
if [ "$#" = 0 ]; then
    for banks in 1 31; do
        for test in std cs lan window cswindow lanwindow put double locw loccs lanlocal overwrite; do
            echo "$banks" "$test"
        done
    done | xargs -P "${JOBS:-1}" -n2 sh tests/release40/check.sh
    python3 tests/release40/audit.py
    exit
fi
stem=$dir/$1-$2
case "$2" in lan*) export LANCE=1 CRYSTAL=1 TRACE=1;; esac
case "$2" in cs*|loccs) export CRYSTAL=1 TRACE=1;; esac
case "$2" in
    std) python3 v12/plan.py "$image" > "$stem.json";plan=$stem.json;;
    cs|lan) export ALLOW_PUT=1; plan=v12/cs.json;;
    put) export ALLOW_PUT=1; plan=v12/put.json;;
    double) export LOCAL_COPY=1; plan=v12/double.json;;
    overwrite) plan=v12/overwrite.json;;
    locw|loccs|lanlocal)
        export LOCAL_COPY=1
        python3 v12/plan.py "$image" | python3 -c 'import json,sys; print(json.dumps([t for t in json.load(sys.stdin) if t["cmd"].startswith(("cp ","dd ","fsck"))]))' > "$stem.json"
        plan=$stem.json;;
    *) plan=v12/window.json;;
esac
python3 v12/run.py "$image" --release 0.27.40 --deps "$DEPS" --banks "$1" \
    --plan "$plan" --csv "$stem.csv" > "$stem.log" 2>&1
