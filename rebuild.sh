#!/bin/sh
# Reconstruire sans écraser les images de démarrage ou de travail.
set -eu
cd "$(dirname "$0")"
builddir=$(mktemp -d)
trap 'rm -rf "$builddir"' EXIT
cp -R kernel-src/. "$builddir/"
cp -R ports pcc65 bin-src x80 bash rootfs contrib docs/manual.md tools/aout.py tools/installbin.py tools/mkman.py "$builddir/"
# Keep the installed release history in sync with the repository.
mkdir -p "$builddir/rootfs/usr/local/265BSD"
cp docs/ascii/*.TXT "$builddir/rootfs/usr/local/265BSD/"
cp docs/contrib/vax/compare.txt "$builddir/contrib/vax/"
cp docs/UPDATE.md "$builddir/rootfs/usr/local/265BSD/UPDATE.TXT"
(
    cd "$builddir"
    TIMER=2 SCANMASK=254 BLOCKS=65535 sh build.sh
)
# Optional host profiling symbols, matched to this exact build.
if [ -n "${PROFILE_DIR:-}" ]; then
    mkdir -p "$PROFILE_DIR"
    cp "$builddir/out/labels" "$PROFILE_DIR/kernel.lbl"
    cp "$builddir/out/gnu/banks/aux.map" "$builddir/out/gnu/banks/functions.json" "$PROFILE_DIR/"
fi
cp "$builddir/out/bsd65.po" rebuilt.po
python3 tools/fsck.py rebuilt.po
if cmp -s 265bsd-025.po rebuilt.po; then
    echo "Image identique à 265bsd-025.po"
else
    echo "Image différente de 265bsd-025.po, vérifier la version de cc65 et les sources."
fi
