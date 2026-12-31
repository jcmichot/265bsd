#!/bin/sh
# FreeBSD only. Use the existing host-only TAP and a disposable disk copy.
set -eu
: "${ROMDIR:?Set ROMDIR to an absolute path}"
test -c /dev/tap65 || { echo "Missing /dev/tap65" >&2; exit 1; }
ifconfig tap65 | grep -q 'inet 192\.168\.65\.1 ' || exit 1
case "${1:-}" in
    uthernet) tag=uthernet:cs8900a ;;
    lancegs) tag=lancegs:smc91c96 ;;
    *) echo "Expected uthernet or lancegs" >&2; exit 2 ;;
esac
case "${2:-}" in ext80|rw3) ;; *) exit 2 ;; esac
case "${3:-}" in ''|twarp) ;; *) exit 2 ;; esac
base=$PWD
work=$(mktemp -d)
peer=''
cleanup() {
    if [ -n "$peer" ]; then kill "$peer" 2>/dev/null || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
cp "${IMAGE:-rebuilt.po}" "$work/work.po"
mkdir "$work/boot"
sh "$base/tools/makeboot.sh" "$work/work.po" "$work/boot"
cd "$work"
mkdir cfg
cat > cfg/apple2ee.cfg <<XML
<mameconfig version="10"><system name="apple2ee"><network>
<device tag=":sl5:$tag" interface="0" />
</network></system></mameconfig>
XML
cat "$base/tools/mame/block.lua" >trace.lua
sed -e '/^local jobs={/a\
 "ifconfig 192.168.65.2/24",
' -e 's/ftpcli 192.0.2.7/ftpcli 192.168.65.1 2121/' \
  -e 's/192\.0\.2\.7/192.168.65.1/g' "$base/tests/allnet/ftp.lua" >>trace.lua
python3 "$base/tests/allnet/tappeer.py" >wire &
peer=$!
"${MAME:-mame}" apple2ee -verbose -rompath "$ROMDIR" -aux "$2" -sl1 mockingboard \
    -sl2 "${3:-}" -sl4 tm2ho -sl5 "$1" -sl6 '' -sl7 booti -share_directory "$work/boot" \
    -window -skip_gameinfo -seconds_to_run 300 -autoboot_delay 1 \
    -autoboot_script "$work/trace.lua" >screen 2>&1 || { cat screen;exit 1; }
cat screen wire
grep -q 'tap: /dev/tap65 open' screen
wait "$peer"
peer=''
cat screen wire >trace
python3 "$base/tests/allnet/check.py" trace
