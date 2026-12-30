#!/bin/sh
# From the project root, after a fresh build and suites/select.sh.
# Arguments: new directory, dependency directory, kernel-only disk, build/out.
set -eu
d=$1
deps=$2
image=$3
logs=tests/llvm10
mkdir -p "$d/new/kernel-src/out"
export TMPDIR="$d"
ln -s "$PWD/tools" "$d/new/tools"
ln -s "$PWD/tests" "$d/new/tests"
cp -R tests/llvm7 "$d/new/kernel-src/w"
cp "$4/labels" "$d/new/kernel-src/out/"
cp "$image" "$d/new/kernel-src/out/bsd65.po"
(
    cd "$d/new/kernel-src"
    ln -s "$deps" deps
    ln -s "$deps" w/deps
    for b in 1 31;do
        python3 w/bench.py mos "$b" >w/mos"$b".log
        python3 w/io.py mos "$b" >w/io-mos-"$b".log
        python3 ../tests/llvm10/count.py count "$b" >w/count"$b".log
        # The original collector consumes the first five fields only.
        awk '$1=="BLOCK"{print $1,$2,$3,$4,$5;next}1' w/count"$b".log >w/bulk-wip7-"$b".log
        python3 ../tests/llvm9/fd.py mos "$b" >w/fd"$b".log
    done
    python3 w/report.py
    python3 w/ioreport.py
    python3 w/combine.py
)
for f in comparaison.csv count1.log count31.log fd1.log fd31.log;do
    cp "$d/new/kernel-src/w/$f" "$logs/wip10/"
done
python3 "$logs/compare.py"
BASE_IMAGE="$image" DEST_IMAGE="$d/tools.po" python3 suites/install.py cksum sum wc strings lex yacc >"$logs/tools-installed"
for b in 1 31;do
    for r in 1 2 3;do
        python3 -u "$logs/utils.py" "$image" "$b" "$deps" >"$logs/cc-$b-$r.log"
        python3 -u "$logs/utils.py" "$d/tools.po" "$b" "$deps" >"$logs/llvm-$b-$r.log"
    done
done
python3 "$logs/report.py"
