#!/bin/sh
# Reconstruire sans écraser les images de démarrage ou de travail.
set -eu
cd "$(dirname "$0")"
builddir=$(mktemp -d)
trap 'rm -rf "$builddir"' EXIT
cp -R kernel-src/. "$builddir/"
cp -R pcc65 bin-src x80 bash rootfs contrib manual.md aout.py installbin.py mkman.py "$builddir/"
(
    cd "$builddir"
    TIMER=2 SCANMASK=254 BLOCKS=65535 sh build.sh
)
cp "$builddir/out/bsd65.po" rebuilt.po
python3 fsck.py rebuilt.po
if cmp -s 265bsd.po rebuilt.po; then
    echo "Image identique à 265bsd.po"
else
    echo "Image différente de 265bsd.po, vérifier la version de cc65 et les sources."
fi
