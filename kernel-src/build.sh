#!/bin/sh
set -eu
mkdir -p out
python3 bash/executor.py
# Conserver les lectures des registres matériels lors de la détection.
for file in clock kernel process memory v7 tty shell net ip transfer nfs; do
    flags=-Oirs
    case "$file" in clock|tty|v7|kernel|process|shell) flags=-Os;; net|ip|transfer|nfs) flags=;; esac
    cc65 -t none --cpu 65c02 $flags -DTIMER="${TIMER:-0}" -DGNU_AUX="${GNU_AUX:-1}" -DSCANMASK="${SCANMASK:-254}" -o "out/$file.s" "$file.c"
    python3 outline.py "out/$file.s"
    ca65 -t none --cpu 65c02 -o "$file.o" "out/$file.s"
done
cl65 -t none -C bsd.cfg --asm-define TIMER="${TIMER:-0}" --cpu 65c02 -m out/kernel.map -Ln out/labels -o out/kernel clock.o kernel.o process.o memory.o v7.o tty.o shell.o net.o ip.o transfer.o nfs.o hw.s u2.s

blocks=$(( ($(wc -c <out/kernel)+511)/512 ))
test "$blocks" -le 50
cl65 -t none --start-addr 0x0800 --asm-define BLOCKS="$blocks" -o out/boot boot.s
for app in hello writer upper fork spawn proctest produce consume sigwatch; do
    cl65 -t none -C app.cfg -o out/"$app" "$app.s"
done
sh bin-src/build.sh
python3 bash/tables.py
python3 bash/grammar205.py
sh x80/build.sh
sh x80/games/build.sh
python3 aout.py
python3 x80/multi/mbuild.py --modules 2 --cache 2 --data-kib 16 -o out/bin/mbtest x80/multi/mbtest.c
python3 bin-src/mp/build.py --banks 3 -o out/bin/mpcheck bin-src/mp/probe.c
python3 bash/arithmetic205.py
python3 bin-src/mp/build.py --banks 3 -o out/bin/b2e out/arith205.c
python3 bash/readline205.py
python3 bash/gnu/build.py out/gnu
python3 bash/gnu/banks.py out/gnu --direct
python3 bash/gnu/link.py out/gnu --aux --direct
cp out/gnu/banks/aux.mp out/bin/bash-2.05b
python3 ports/hack/build.py out/bin/hack
python3 mkman.py
python3 image.py
