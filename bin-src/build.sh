#!/bin/sh
# Lier séparément chaque commande, sans symboles ni adresses du noyau.
set -eu
mkdir -p out/bin
ca65 bin-src/start.s -o out/start.o
for name in join checkeq tsort cal comm factor primes fgrep look split random tty yes true false clear mem ticks echo sleep more pwd size uname hostname cp sum cat wc cmp expr printf basename dirname touch sort uniq cut rev nl tac tr tee let head tail rm mkdir rmdir; do
    src=commands
    case "$name" in
        cmp|comm) src=v7-compare;;
        cal|split|join|tsort|checkeq|uniq) src=v7-$name;;
        look|fgrep) src=v7-findline;;
        factor|primes|random|tty|yes|true|false) src=v7-small;;
        echo|sum|cat|wc|basename) src=v7-$name;;
        clear|mem|ticks|sleep|pwd|size|cp) src=system;;
        uname|hostname) src=identity;;
        more) src=more;;
        let) src=arithmetic;;
        head|tail) src=lines;;
        rm|mkdir|rmdir) src=paths;;
    esac
    cc65 -t none --cpu 65c02 -Os -D "CMD_$name" -o out/user.s bin-src/$src.c
    ca65 out/user.s -o out/user.o
    ld65 -C bin-src/user.cfg -o out/bin/"$name" out/start.o out/user.o none.lib
    case "$name" in
        clear|mem|ticks|echo|sleep|more|pwd|size|uname|hostname|cp|let|expr|cat|wc|tee|basename|dirname|printf|sum|cmp|touch|sort|uniq|rev|nl|tac|tr|head|rm|mkdir|rmdir)
            sed 's/start=\$8000,size=\$1B80/start=$8100,size=$1A80/' bin-src/user.cfg >out/alt.cfg
            ld65 -C out/alt.cfg -o out/alt.bin out/start.o out/user.o none.lib
            python3 bin-src/relocate.py out/bin/"$name" out/alt.bin;;
    esac
done
