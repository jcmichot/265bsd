#!/bin/sh
# Run from the repository root. Every test writes a private disk copy.
# Optional third argument is a read-only 0.27.15 reference image.
set -eu
deps=${1:?Apple2js dependency directory}
logs=${2:?Directory for test logs}
baseline=${3:-}
image=265bsd-02739.po
mkdir -p "$logs"
run() {
    label=$1
    shift
    echo "$label"
    if ! "$@" >"$logs/$label.log" 2>&1; then
        tail -40 "$logs/$label.log" >&2
        exit 1
    fi
}
run source python3 tests/kr_source.py
run kr python3 tests/kr-current/run.py "$deps" --banks 1 --full-copy --image "$image"
run reject python3 tests/pcc-ext/reject.py "$deps" 1
run tables python3 tests/cctables.py "$deps" 1 "$image"
run large python3 tests/ov32.py "$deps" 1 "$image" --large
run bound env BOUNDARY=1 MEMBERS=96 python3 tests/arena-link.py "$deps" 1 "$image"
for n in 1 7 31; do
    if [ -n "$baseline" ]; then
        run "cc15-$n" python3 tests/ccbench16.py "$deps" "$n" "$baseline"
        run "sym15-$n" env SIZES=75 TEST_IMAGE="$baseline" python3 tests/pcc-symbols.py "$deps" "$n"
    fi
    run "v7lib-$n" python3 tests/v7check.py "$deps" "$n" "$image"
    run "cc16-$n" python3 tests/ccbench16.py "$deps" "$n" "$image"
    run "sym16-$n" env SIZES=75 TEST_IMAGE="$image" python3 tests/pcc-symbols.py "$deps" "$n"
    for probe in ccmodes ccwin ccx80; do
        run "$probe-$n" python3 "tests/$probe.py" "$deps" "$n" "$image"
    done
    run "ov32-$n" python3 tests/ov32.py "$deps" "$n" "$image" --cc
    run "brk32-$n" env TEST_IMAGE="$image" python3 tests/pcc32.py "$deps" "$n"
    run "ansi-$n" python3 ports/ansi/test.py "$image" "$deps" "$n" --full
    run "pascal-$n" python3 ports/pascal/test.py "$deps" "$n" "$image" hello xmix numfile pix pxp
done
echo "All native toolchain tests passed"
