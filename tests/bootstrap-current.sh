#!/bin/sh
# One pass per isolated Apple2js invocation. Only the guest compiler, as,
# osplit and bld generate code. Python moves the guest files between images.
set -eu
deps=$1
out=$2
boot=${BSD65_BOOT:-265bsd-02740.po}
shift 2
mkdir -p "$out"
export PYTHONPATH=.
if [ "$#" = 0 ]; then
    set -- pcc pcc1 pcc2 pcc16 pccg16 pccpack pccw pccx
fi
status=0
build_pass() {
    case "$1" in
        pcc1|pcc2)
            unit=front
            if [ "$1" = pcc2 ]; then unit=back; fi
            python3 tests/compact-current.py "$deps" "$unit" "$out/$1.bin" --boot "$boot" ;;
        *)
            python3 tests/extended.py "$deps" "$1" --boot "$boot" \
                --fast-copy --assemble --image "$out/$1.po" &&
            python3 tests/linkwide.py "$deps" "$1" "$out/$1.po" \
                "$out/$1.bin" --boot "$boot" ;;
    esac
}
for pass do
    if [ -e "$out/$pass.log" ]; then
        echo "Existing log for $pass" >&2
        exit 1
    fi
    if build_pass "$pass" >"$out/$pass.log" 2>&1; then
        echo "OK $pass"
    else
        echo "FAILED $pass" >&2
        status=1
    fi
done
exit "$status"
