#!/bin/sh
# Only the Pascal and Fortran tools use LLVM. Keep all shared tools from cc65.
set -eu
set -- $(awk '$2 ~ /^(pas|f77)/ || $2=="pc" || $2=="pix" || $2=="pxp"{print $2}' suites/installed)
test "$#" = 39
python3 suites/install.py "$@"
