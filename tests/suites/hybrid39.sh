#!/bin/sh
# Build exactly the selected LLVM passes on the freshly linked cc65 base.
set -eu
export BASE_IMAGE=base39.po
rm -f suites/mixed39.tmp
python3 suites/build.py $(awk '{print $2}' tests/llvm8/installed)
sh tests/llvm12/compile.sh
DEST_IMAGE=suites/mixed39.tmp sh suites/select.sh
BASE_IMAGE=suites/mixed39.tmp DEST_IMAGE=suites/hybrid39.tmp python3 suites/install.py cksum sum wc strings lex yacc grep fgrep sort uniq cmp awk sed dd
(cd vi2 && python3 install.py ../suites/hybrid39.tmp ../rebuilt.po)
sh rsync/build.sh
sh net3/build.sh
python3 tools/fsck.py rebuilt.po
python3 tests/release-check.py rebuilt.po 0.27.39
python3 tests/release39/profile.py rebuilt.po
python3 tests/release39/content.py rebuilt.po
if [ -f 265bsd-02739.po ]; then
    cmp rebuilt.po 265bsd-02739.po
    echo 'PASS 0.27.39 identical image'
fi
