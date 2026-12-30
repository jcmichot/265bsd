#!/bin/sh
# Le répertoire deps doit contenir apple, cpu et ts comme dans le banc BSD65.
set -eu
base=$(pwd)
deps=$(cd "$1" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp tests/test-apple2js.cjs "$tmp/boot.cjs"
ln -s "$deps" "$tmp/deps"
cd "$tmp"
cp "$base/265bsd-02716.po" "$tmp/jobs.po"
export IMAGE="$tmp/jobs.po" TIMER=2
run(){
    echo "Testing $*"
    env "$@" node boot.cjs --console </dev/null
}
run JOBS_TEST=1 MB_SLOT=1 BANKS=1
run JOBS_TEST=1 MB_SLOT=1 BANKS=32
