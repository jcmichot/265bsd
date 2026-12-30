#!/bin/sh
set -eu
ODD=1 sh v12/test.sh 12 extra 1 lan
sh v12/test.sh 12 extra 1 oddcs
LOSS=1 sh v12/test.sh 12 validatedloss 1 cs
LOSS=1 sh v12/test.sh 12 validatedloss 1 lan
