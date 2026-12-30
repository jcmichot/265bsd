set -eu
export TIMER=2
mos-clang -mcpu=mos65c02 -Oz -ffreestanding -S w/id.c -o w/id.s
for unit in leaf fast v7mos inode core tree; do
    opt=-Oz
    case " ${SPEED_UNITS-fast} " in *" $unit "*) opt=-O2;; esac
    mos-clang -mcpu=mos65c02 "$opt" -ffreestanding -S w/$unit.c -o w/$unit.s
done
python3 w/adapt.py
python3 w/link.py
python3 w/extend.py
python3 w/v7bridge.py
python3 w/install5.py
python3 w/tight.py
python3 w/install6.py
python3 w/install7.py
python3 w/install10.py
python3 w/install11.py
python3 w/relax.py
sed -n '13,18p' base.sh | sh -e
