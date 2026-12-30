#!/bin/sh
# Run inside the transient build, keeping guest opcodes identical.
set -eu
cp out/kernel before
awk '/^\.proc/ {sub(/:.*/,"",$2);print ".export " $2}' out/v7.s >>out/v7.s.new
cat out/v7.s out/v7.s.new > out/profile.s
rm out/v7.s.new
ca65 -t none --cpu 65c02 -o v7.o out/profile.s
export TIMER=2
sed -n '13p' build.sh | sh -e
cmp before out/kernel
grep -E '\._(create|linkfile|unlinkfile|inodeAddress|readblk|syncblk|v7Slot|hits|misses)$' out/labels
