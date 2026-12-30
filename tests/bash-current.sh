#!/bin/sh
# Run the installed GNU shell or the legacy 1.14.7 tests on a private disk.
set -eu
deps=$(cd "${1:?Apple2js deps directory required}" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
case "${3:-bash205}" in
    bash205)
        python3 bash/gnu/build.py "$work/gnu"
        python3 bash/gnu/banks.py "$work/gnu"
        python3 bash/gnu/link.py "$work/gnu" --aux
        python3 tests/gnu-aux.py "$deps" "${2:-64}" "$work/gnu"
        ;;
    bash)
        ln -s "$deps" "$work/deps"
        cp tests/test-apple2js.cjs "$work/test.cjs"
        export IMAGE="$PWD/265bsd-02716.po" BANKS="${2:-1}" TIMER=2
        (cd "$work" && node test.cjs --bash)
        ;;
    *) echo "Use bash or bash205" >&2; exit 2 ;;
esac
