#!/bin/sh
set -eu
for game in ${GAMES:-fish backgammon arithmetic quiz hangman fortune chess lantern}; do
    cc65 -t none --cpu 65c02 -Os x80/games/$game.c -o out/$game.s
    ca65 out/$game.s -o out/$game.o
    ld65 -C x80/x.cfg -m out/$game.map -o out/bin/$game out/xstart.o out/$game.o out/libx80.a none.lib
done
