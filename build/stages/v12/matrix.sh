#!/bin/sh
set -eu
mkdir -p v12/log
sha256sum -c v12/SHA256.txt
for n in 1 31
do
    for test in lan cs std window lanwindow cswindow put locw loccs lanlocal overwrite double
    do
        echo "$n" "$test"
    done
done | xargs -P "${JOBS:-1}" -n2 sh v12/test.sh 12 final
