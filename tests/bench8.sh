#!/bin/sh
# Run from the 265bsd directory. Arguments are a fresh work directory,
# Apple2js dependencies, disk image, and the matching build output.
set -eu
mkdir -p "$1/kernel-src/out"
ln -s "$PWD/tools" "$1/tools"
ln -s "$PWD/tests" "$1/tests"
cp -R tests/llvm7 "$1/kernel-src/w"
cp "$4/labels" "$1/kernel-src/out/"
cp "$3" "$1/kernel-src/out/bsd65.po"
cd "$1/kernel-src"
ln -s "$2" deps
ln -s "$2" w/deps
run_bank(){
    python3 w/bench.py mos "$1" >w/mos"$1".log &&
    python3 w/io.py mos "$1" >w/io-mos-"$1".log &&
    python3 w/bulk.py wip7 "$1" >w/bulk-wip7-"$1".log
}
run_bank 1 &
pid=$!
run_bank 31
wait "$pid"
python3 w/report.py
python3 w/ioreport.py
python3 w/combine.py
