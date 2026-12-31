#!/bin/sh
# Usage: sh tools/makeboot.sh disk.po private-directory
# The SmartPort and MAME loaders share the kernel count and DHGR table.
set -eu
disk=${1:?missing V7 disk}
dir=${2:?missing private directory}
loader=$(dirname "$0")/logo/bin/mame.bin
out=$dir/START.PO
if [ "$(wc -c < "$loader" | tr -d '[:space:]')" != 512 ] ||
   [ "$(wc -c < "$disk" | tr -d '[:space:]')" != 33553920 ]; then
    echo "Invalid loader or V7 disk size" >&2
    exit 1
fi
# Never follow an existing path, even a dangling symbolic link.
[ ! -e "$out" ] && [ ! -L "$out" ] || exit 1
(set -C; cat "$loader" > "$out")
# dd diagnostics include routine transfer counts. Keep failures visible.
patch_field() {
    dd if="$disk" of="$out" bs=1 skip="$1" seek="$1" count="$2" conv=notrunc 2>"$dir/dd.err" ||
        { cat "$dir/dd.err" >&2; exit 1; }
    rm -f "$dir/dd.err"
}
patch_field 134 1
patch_field 480 31
# BOOTi expects an 8 MiB disk. Only the first block needs storage.
truncate -s 8388608 "$out"
