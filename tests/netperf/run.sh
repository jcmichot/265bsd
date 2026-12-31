#!/bin/sh
# Linux, MAME 0.289. Run from the repository root with absolute ROMDIR.
set -eu
: "${ROMDIR:?Set ROMDIR}"
root=$PWD
export CARD=$1 LAB_SERVER=192.168.65.1 SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
dir=$(mktemp -d)
export LAB_DIR=$dir
trap 'rm -rf "$dir"' EXIT
cp "$2" "$dir/work.po"
share=$(mktemp -d "$dir/boot.XXXXXXXX")
sh "$root/tools/makeboot.sh" "$dir/work.po" "$share"
cd tests/netperf
python3 config.py "$dir/work.po"
cat ../../tools/mame/block.lua console.lua >"$dir/test.lua"
ln -s "$root/tools" "$dir/tools"
case "$CARD" in
    wiz)
        slot=''
        export BSD65_NETLAB=$dir
        mkfifo "$dir/request" "$dir/response"
        python3 peer.py "$dir" &
        peer=$!
        trap 'kill "$peer" 2>/dev/null || true; rm -rf "$dir"' EXIT
        ;;
    uthernet|lancegs)
        slot=$CARD
        tag=uthernet:cs8900a
        if [ "$slot" = lancegs ]; then tag=lancegs:smc91c96; fi
        cc -shared -fPIC ../allnet/mock.c -ldl -o "$dir/mock.so"
        mkdir "$dir/cfg"
        echo "<mameconfig version=\"10\"><system name=\"apple2ee\"><network><device tag=\":sl5:$tag\" interface=\"0\" /></network></system></mameconfig>" >"$dir/cfg/apple2ee.cfg"
        ;;
    *) exit 2 ;;
esac
set -- "${MAME:-mame}" apple2ee -rompath "$ROMDIR" -aux "${AUX:-rw3}" -sl1 mockingboard -sl2 "${CPU:-}" -sl4 '' -sl5 "$slot" -sl6 '' -sl7 booti -share_directory "$share" -autoboot_delay 1 -autoboot_script "$dir/test.lua" -video none -sound none -nothrottle -frameskip 10 -skip_gameinfo -seconds_to_run 1400
if [ "$CARD" = wiz ]; then
    (cd "$dir"; "$@")
else
    python3 peer.py env LD_PRELOAD="$dir/mock.so" "$@" -cfg_directory "$dir/cfg"
fi
