#!/bin/sh
# Each guest runs on a private disk copy.
set -eu
export TRACE=1 ALLOW_PUT=1 MIXED_FTP=1 UNFSD="$PWD/tmp5/nfs.py"
dir=tests/release41
run_case(){
    case $1 in lan) export CRYSTAL=1 LANCE=1;;cs) export CRYSTAL=1;;esac
    python3 v12/run.py 265bsd-02741.po --release 0.27.41 --banks "$3" \
      --plan "tmp5/$1-$2.json" --csv "$dir/$1-$2.csv" >"$dir/$1-$2.log" 2>&1
}
pids=""
for card in w cs lan; do
    run_case "$card" ram 31 &
    pids="$pids $!"
    run_case "$card" small 1 &
    pids="$pids $!"
done
run_case w full 31 &
pids="$pids $!"
run_case w cross 31 &
pids="$pids $!"
for pid in $pids; do wait "$pid"; done
python3 tests/release41/audit.py
