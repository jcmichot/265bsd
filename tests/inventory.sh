#!/bin/sh
# Paramètre : répertoire contenant deps, w5100.cjs et cs8900.cjs.
set -eu
src=$(cd "$1" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export IMAGE="$PWD/265bsd-02716.po" TIMER=2 BANKS=1
cp tests/inventory.cjs tests/inventory.commands "$tmp/"
for f in deps w5100.cjs cs8900.cjs;do ln -s "$src/$f" "$tmp/$f";done
cd "$tmp"
TC_RUN=1 RTC_MODEL=tc CLOCK_SLOT=5 node inventory.cjs --console <inventory.commands >tc
grep -q 'ThunderClock tested .*found slot 5' tc
grep -q 'Cards: new scan' tc
grep -q 'real [1-9].*RTC 1s' tc
node inventory.cjs --console <inventory.commands >tm
grep -q 'real .*ms  user .*ms  sys .*IRQ 1024 Hz' tm
for card in services both crystal;do
    printf 'cards probe\ncards\n.exit\n' | CARD=$card node inventory.cjs --console >"$card"
done
grep -q 'Super Serial Card .*found slot 2' services
grep -q 'W5100 tested .*found slot 3' both
grep -q 'CS8900A: not probed' both
grep -q 'CS8900A tested .*found slot 5' crystal
echo "cards and time OK"
