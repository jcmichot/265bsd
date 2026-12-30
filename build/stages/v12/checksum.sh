#!/bin/sh
set -eu
for card in cs lan
do
    if [ "$card" = lan ]; then export LANCE=1; fi
    stem=v12/log/corrupt-$card
    CRYSTAL=1 CORRUPT=1 TRACE=1 python3 v12/run.py v12/V7-02739-WIP12.po \
        --banks 1 --deps "$DEPS" --plan v12/checksum.json \
        --csv "$stem.csv" >"$stem.log" 2>&1
done
