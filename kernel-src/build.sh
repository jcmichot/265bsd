#!/bin/sh
set -eu
mkdir -p out
# Conserver les lectures des registres matériels lors de la détection.
for file in clock kernel process v7 tty shell net ip transfer nfs; do
    flags=-Oirs
    case "$file" in clock|tty|v7|kernel|process|shell) flags=-Os;; net|ip|transfer|nfs) flags=;; esac
    cc65 -t none --cpu 65c02 $flags -DTIMER="${TIMER:-0}" -DSCANMASK="${SCANMASK:-254}" -o "out/$file.s" "$file.c"
    python3 outline.py "out/$file.s"
    ca65 -t none --cpu 65c02 -o "$file.o" "out/$file.s"
done
cl65 -t none -C bsd.cfg --asm-define TIMER="${TIMER:-0}" --cpu 65c02 -m out/kernel.map -Ln out/labels -o out/kernel clock.o kernel.o process.o v7.o tty.o shell.o net.o ip.o transfer.o nfs.o hw.s u2.s

blocks=$(( ($(wc -c <out/kernel)+511)/512 ))
test "$blocks" -le 50
cl65 -t none --start-addr 0x0800 --asm-define BLOCKS="$blocks" -o out/boot boot.s
for app in hello writer upper fork spawn proctest produce consume sigwatch; do
    cl65 -t none -C app.cfg -o out/"$app" "$app.s"
done
sh bin-src/build.sh
python3 bash/tables.py
sh x80/build.sh
python3 aout.py
python3 mkman.py
python3 image.py
