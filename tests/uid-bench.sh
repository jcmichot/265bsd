#!/bin/sh
set -eu
d=tests/v7cache
out=tests/results/ref-02733
mkdir -p "$out"
for user in base root demo; do
    img=265bsd-02733.po
    export BENCH_USER=$user MATCH_UID=1 SINGLE_OPEN=1
    lbl=$d/uid.lbl
    if [ "$user" = base ]; then
        img=265bsd-02732.po
        lbl=tests/results/ref-02732/kernel.lbl
        export BENCH_USER=root
        unset SINGLE_OPEN
    fi
    for test in names bench;do
        SPLIT=2 python3 $d/$test.py "${DEPS:?Set DEPS}" "$img" "$lbl" >"$out/$user-$test.json" 2>"$out/$user-$test.log" &
    done
done
wait
d=tests/results/ref-02733
img=265bsd-02733.po
python3 tests/uid-console.py "${DEPS:?Set DEPS}" 265bsd-02732.po root >$d/base-console.log 2>&1 &
CACHE_TEST=1 python3 tests/uid-console.py "${DEPS:?Set DEPS}" $img root >$d/root-console.log 2>&1 &
python3 tests/uid-console.py "${DEPS:?Set DEPS}" $img demo >$d/demo-console.log 2>&1 &
wait
python3 tests/uid-report.py
