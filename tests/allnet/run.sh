#!/bin/sh
# Linux, MAME with the TAP backend. Run from the project directory.
# ROMDIR must be absolute. Never open the reference image for writing.
set -eu
: "${ROMDIR:?Set ROMDIR to the Apple II ROM directory}"
base=$(pwd)
fixture="$base/tests/allnet"
card=${1:-uthernet}
ram=${2:-ext80}
cpu=${3:-}
script=${4:-console}
case "$card" in
    uthernet) tag=uthernet:cs8900a ;;
    lancegs) tag=lancegs:smc91c96 ;;
    wiz) tag=; card="" ;;
    *) exit 2 ;;
esac
case "$script" in console|privileges|services|bulk|ftp|flood) ;; *) exit 2 ;; esac
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp "${IMAGE:-265bsd-02750.po}" "$work/work.po"
mkdir "$work/boot"
sh "$base/tools/makeboot.sh" "$work/work.po" "$work/boot"
cd "$work"
mkdir cfg
cc -fPIC -shared -o mock.so "$fixture/mock.c" -ldl
cp "$base/tools/mame/block.lua" trace.lua
if [ -n "$tag" ];then
    cat >cfg/apple2ee.cfg <<XML
<mameconfig version="10"><system name="apple2ee"><network>
<device tag=":sl5:$tag" interface="0" />
</network></system></mameconfig>
XML
    if [ "$card" = lancegs ] && [ "${TRACE_LAN:-0}" = 1 ]; then
        sed "3r $fixture/lantrace.lua" "$fixture/$script.lua" >>trace.lua
    else
        cat "$fixture/$script.lua" >>trace.lua
    fi
else
    sed "3r $fixture/w5100.lua" "$fixture/$script.lua" >>trace.lua
fi
export SUITE="$script"
if [ "$script" = services ] && [ -n "$tag" ];then export ACCEPT_TEST=1;fi
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
python3 "$fixture/peer.py" env LD_PRELOAD="$work/mock.so" "${MAME:-mame}" \
    apple2ee -rompath "$ROMDIR" -aux "$ram" -sl1 mockingboard -sl2 "$cpu" \
    -sl4 tm2ho -sl5 "$card" -sl6 '' -sl7 booti -share_directory "$work/boot" \
    -video none -sound none "${PACE:--nothrottle}" -frameskip 10 -skip_gameinfo \
    -seconds_to_run 350 -autoboot_delay 1 -autoboot_script "$work/trace.lua" >trace 2>&1 || { cat trace;exit 1; }
cat trace
python3 "$fixture/check.py" trace
