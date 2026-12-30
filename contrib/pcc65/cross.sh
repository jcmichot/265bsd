#!/bin/sh
# Crée les deux passes dans un même exécutable pour l'hôte.
set -eu
cd "$(dirname "$0")"
case "${1:-}" in
    --check)
        tmp=$(mktemp -d)
        trap 'rm -rf "$tmp"' EXIT
        byacc -b "$tmp/y" mip/cgram.y
        cp tables.py "$tmp"
        (cd "$tmp" && python3 tables.py)
        cmp grammar.h "$tmp/grammar.h"
        cmp pcc.tbl "$tmp/pcc.tbl"
        ;;
esac
"${CC:-cc}" -std=c99 -DHOST -O2 front.c back.c -o pcc65-host
./pcc65-host pcc.tbl sync.c | grep -q 'jsr _sync'
./pcc65-host pcc.tbl test.c | grep -q 'jsr _mul16'
