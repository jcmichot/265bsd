#!/bin/sh
# Install only missing ROMs. Keep incomplete downloads out of MAME's search path.
set -eu
dest=${ROMDIR:-"$HOME/roms"}
mkdir -p "$dest"
cd "$dest"
tmp=$(mktemp -d .getrom.XXXXXX)
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM

download() {
    if command -v fetch >/dev/null 2>&1; then
        fetch -o "$1" "$2"
    else
        curl -fL -o "$1" "$2"
    fi
}

install_rom() {
    [ ! -e "$1" ] || return 0
    case "$2" in
        https://*) download "$tmp/file" "$2" ;;
        *)
            if [ ! -s "$tmp/collection.zip" ]; then
                download "$tmp/collection.zip" "$URL/APPLE%20Computer%20and%20Peripheral%20Card%20Roms%20Collection.zip"
            fi
            unzip -p "$tmp/collection.zip" "$2" > "$tmp/file" ;;
    esac
    case "$1" in
        *.zip) unzip -tq "$tmp/file" >/dev/null ;;
        *) test "$(wc -c < "$tmp/file" | tr -d ' ')" = "$3" ||
            { echo "Unexpected ROM size for $1" >&2; exit 1; } ;;
    esac
    mv "$tmp/file" "$1"
}

mkdir -p apple2ee a2tmstho a2diskiing d2fdc a2twarp

URL="https://mirrors.apple2.org.za/ftp.apple.asimov.net/emulators/rom_images"
install_rom apple2ee/342-0304-a.e10 "Apple IIe CD Enhanced - 342-0304-A - 2764.bin" 8192
install_rom apple2ee/342-0303-a.e8 "Apple IIe EF Enhanced - 342-0303-A - 2764.bin" 8192
install_rom apple2ee/341-0132-d.e12 "Apple IIe Keyboard - 342-0132-D - 2716.bin" 2048
install_rom apple2ee/342-0265-a.chr "Apple IIe Video Enhanced - 342-0265-A - 2732.bin" 4096
install_rom 'a2tmstho/ae timemaster ii h.o. rom rev. 5.bin' "$URL/TimeMaster_II_HO_ROM_v5.bin" 4096
install_rom d2fdc/341-0028-a.rom "$URL/Apple%20Disk%20II%2016%20Sector%20Interface%20Card%20ROM%20P6%20-%20341-0028.bin" 256
install_rom a2diskiing/341-0027-a.p5 "$URL/Apple%20Disk%20II%2016%20Sector%20Interface%20Card%20ROM%20P5%20-%20341-0027.bin-with-D4-D7%20data%20bits%20swapped.bin" 256
install_rom votrsc01a.zip "https://archive.org/download/mame-0.264-roms-non-merged/MAME%200.264%20ROMs%20%28non-merged%29/votrsc01a.zip" 0
install_rom a2mouse.zip "https://archive.org/download/mame-0.264-roms-non-merged/MAME%200.264%20ROMs%20%28non-merged%29/a2mouse.zip" 0
install_rom 'a2twarp/ae transwarp rom v1.4.bin' "AE TransWarp v1.4 ROM - 2732.bin" 4096
