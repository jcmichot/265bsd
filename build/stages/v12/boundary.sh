#!/bin/sh
# Exercise the exact end of disk staging, one byte over and three windows.
set -eu
BAND_BYTES=126976 sh v12/test.sh 12 edge-at 31 band
CRYSTAL=1 BAND_BYTES=126977 sh v12/test.sh 12 edge-after 31 band
LANCE=1 CRYSTAL=1 BAND_BYTES=196615 sh v12/test.sh 12 edge-three 31 band
BAND_BYTES=74240 sh v12/test.sh 12 edge-small 1 band
CRYSTAL=1 BAND_BYTES=74241 sh v12/test.sh 12 edge-over 1 band
