#!/usr/bin/env python3
"""Installe le logo DHGR ou reconstruit le lanceur du disque V7."""
import argparse
from pathlib import Path
import struct
import sys

KIT = Path(__file__).resolve().parent


def bootblock(name, blocks, data, color, frames):
    """Paramètre la fin du bloc zéro sans toucher au pilote placé à $0880."""
    boot = bytearray((KIT / 'bin' / (name + '.bin')).read_bytes())
    if len(boot) != 512 or boot[134] != 44 or not 1 <= len(blocks) <= 13:
        raise ValueError("Chargeur ou nombre de blocs incompatible")
    struct.pack_into('<BBBH', boot, 0x1e0, len(blocks) * 2, color, frames, sum(data) & 65535)
    for index, block in enumerate(blocks):
        struct.pack_into('<H', boot, 0x1e5 + 2 * index, block)
    return boot


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--image', type=Path)
    parser.add_argument('--launcher', type=Path)
    args = parser.parse_args()
    sys.path.insert(0, str(KIT.parent))
    from installbin import Volume
    disk = bytearray(args.source.read_bytes())
    # This bootloader relocates 43 to 45 sectors from block 1026.
    if disk[134] not in (43, 44, 45):
        parser.error('Taille de noyau incompatible')
    volume = Volume(disk)
    data = (KIT/'assets/LOGO.DHR.rle').read_bytes()
    name = 'bootlogo.rle'
    # Older images kept the logo in the root directory.
    parent = 2 if name in volume.entries(2) else volume.entries(2)['etc']
    if name not in volume.entries(parent):
        if not args.image:
            parser.error('Logo absent du disque V7')
        volume.file(parent, name, data, 0o100444)
    inode = volume.entries(parent)[name]
    if volume.bytes(inode) != data:
        parser.error('Logo V7 incompatible')
    options = (list(volume.blocks(inode)), data, True, 60)
    if args.image:
        count = disk[134]
        disk[:512] = bootblock('smartport', *options)
        disk[134] = count
        args.image.write_bytes(disk)
    if args.launcher:
        args.launcher.parent.mkdir(exist_ok=True, parents=True)
        with args.launcher.open('wb') as f:
            launcher = bootblock('mame', *options)
            launcher[134] = disk[134]
            f.write(launcher)
            f.truncate(8*1024*1024)


if __name__ == '__main__':
    main()
