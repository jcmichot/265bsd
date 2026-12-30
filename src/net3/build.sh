#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
sh mnt3/build.sh
sh nfs3/build.sh
mkdir -p net3/out
python3 nfs3/build.py net3/scan.c net3/out/smbmount -DSMB
python3 nfs3/build.py net3/scan.c net3/out/nfsmount
python3 nfs3/build.py net3/fetch.c net3/out/smbread -DSMB
python3 nfs3/build.py net3/fetch.c net3/out/nfsread
python3 nfs3/build.py net3/index.c net3/out/netindex
python3 nfs3/build.py net3/command.c net3/out/smb
python3 nfs3/build.py net3/command.c net3/out/smbprobe -DPROBE
python3 net3/install.py
python3 tools/fsck.py net3/out/network.po
mv net3/out/network.po rebuilt.po
