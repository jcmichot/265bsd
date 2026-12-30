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
export IMAGE="$base/265bsd-02716.po" TIMER=2
run(){
    echo "Testing $*"
    env "$@" node boot.cjs --console </dev/null
}
run MB_SLOT=1 EVENT_TEST=2
run MB_SLOT=5 NOIRQ=1 EVENT_TEST=2
run MB_SLOT=1 RTC_MODEL=none EVENT_TEST=2
run MB_SLOT=1 MB_SILENT=1 EVENT_TEST=1
run MB_SLOT=1 MB_SILENT=1 NOIRQ=1 EVENT_TEST=0
run MB_SLOT=1 MB_MIRROR=1 NOIRQ=1 EVENT_TEST=0
run RTC_MODEL=tc TC_IRQ=1 EVENT_TEST=3
run RTC_MODEL=tc EVENT_TEST=0
run EVENT_TEST=1
run MOUSE_SLOT=6 EVENT_TEST=4
run MOUSE_SLOT=2 MOUSE_HZ=50 EVENT_TEST=4
run MOUSE_SLOT=6 MB_SLOT=1 EVENT_TEST=2
run MOUSE_SLOT=6 MB_SLOT=1 PREFERENCE=4 MOUSE_HZ=50 EVENT_TEST=4
run MOUSE_SLOT=6 MOUSE_SILENT=1 EVENT_TEST=1
run MOUSE_SLOT=6 MOUSE_STUCK=1 NOIRQ=1 EVENT_TEST=0
run MOUSE_SLOT=6 PREFERENCE=5 EVENT_TEST=0
run MOUSE_SLOT=6 RTC_MODEL=tc TC_IRQ=1 EVENT_TEST=3
echo 'Timer scenarios PASS'
