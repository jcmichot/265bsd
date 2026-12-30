#!/bin/sh
# Depuis le répertoire extrait, passer le dossier contenant deps/.
set -eu
src=$(cd "$1" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ln -s "$src/deps" "$tmp/deps"
cp tests/disk2.cjs tests/disk2.commands tests/prodos.py "$tmp"
export IMAGE="$PWD/265bsd-02716.po" TIMER=2 FDS=56
cd "$tmp"
FLOPPY140=1 python3 prodos.py
node disk2.cjs --console <disk2.commands >screen.log
for slot in 5 6; do
    for drive in 1 2; do
        grep -q "SLOT-$slot-DRIVE-$drive" screen.log
        grep -q "/dev/fds${slot}d${drive}  *140[.]0KiB" screen.log
    done
done
echo "Disk II x 4 OK"
