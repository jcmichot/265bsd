#!/bin/sh
# Run from the source root. Requires a prepared private TAP segment, a
# DHCP server and MAME with the FreeBSD tap65 backend selected as index 0.
# Each run uses its own writable copy. Quit MAME to advance to the next.
set -eu
: "${ROMDIR:?set ROMDIR to the Apple ROM directory}"
image=${1:-265bsd-inet.po}
test -r "$image" && test -c /dev/tap65 || exit 1
root=$PWD
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
mkdir "$dir/cfg"
for card in uthernet lancegs; do
    case "$card" in
        uthernet) chip=cs8900a ;;
        lancegs) chip=smc91c96 ;;
    esac
    for aux in ext80 rw3; do
        for cpu in '' twarp; do
            cp "$image" "$dir/work.po"
            share=$(mktemp -d "$dir/boot.XXXXXXXX")
            sh "$root/tools/makeboot.sh" "$dir/work.po" "$share"
            cat >"$dir/cfg/apple2ee.cfg" <<XML
<mameconfig version="10"><system name="apple2ee"><network>
<device tag=":sl5:$card:$chip" interface="0" />
</network></system></mameconfig>
XML
            echo "$card $aux ${cpu:-native} - run dhcp, ifconfig, dns, nslookup and ping"
            (cd "$dir" && "${MAME:-mame}" apple2ee -rompath "$ROMDIR" -window \
                -aux "$aux" -sl1 mockingboard -sl2 "$cpu" -sl4 tm2ho -sl5 "$card" \
                -sl6 '' -sl7 booti -share_directory "$share" -verbose \
                -autoboot_delay 1 -autoboot_script "$root/tools/mame/block.lua")
        done
    done
done
