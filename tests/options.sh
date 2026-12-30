#!/bin/sh
# Capturer les arguments, y compris le slot vide, sans toucher au disque utilisateur.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp mame-run.sh "$tmp"
cd "$tmp"
touch 265bsd-02744.po
cat >mame <<'PY'
#!/usr/bin/env python3
import os,sys
a=sys.argv
i=a.index('-window')
assert a[i:i+6]==['-window','-nomaximize','-resolution','960x720','-aux','rw3']
slots={int(x[-1]):a[j+1] for j,x in enumerate(a) if x.startswith('-sl')}
rtc=os.getenv('RTC','tm2ho')
slot=int(os.getenv('RTC_SLOT','4')) if rtc!='nsc' else 0
assert slots[6 if slot==7 else 7]=='booti'
assert os.environ['BSD65_BOOT_SLOT']==('6' if slot==7 else '7')
if slot:
    assert slots[slot]==rtc
else:
    assert slots[4]=='' and 'tm2ho' not in a and 'thclock' not in a
if os.getenv('PHASOR')=='1':
    assert slots[1]=='phasor' and 'mockingboard' not in a
elif slot!=1:
    assert (slots.get(1)=='mockingboard')==(os.getenv('MOCKINGBOARD','1')=='1')
if slot!=2:
    assert slots[2]=='twarp'
fd=int(os.getenv("DISKII","0"))
if fd: assert slots[6]=="diskiing"
if fd==2: assert slots[5]=="diskiing"
if slot!=5 and fd!=2:
    assert (slots.get(5)=='uthernet')==(os.environ.get('UTHERNET','1')=='1')
if os.getenv('APPLEMOUSE')=='1' or os.getenv('EVENTTIMER')=='mouse':
    assert slots[6]=='mouse'
print('MAME CLI PASS')
PY
chmod +x mame
PHASOR=1 EVENTTIMER=via PATH="$tmp:$PATH" sh mame-run.sh
if PHASOR=1 RTC_SLOT=1 PATH="$tmp:$PATH" sh mame-run.sh; then exit 1; fi
PATH="$tmp:$PATH" sh mame-run.sh
MOCKINGBOARD=0 PATH="$tmp:$PATH" sh mame-run.sh
UTHERNET=0 PATH="$tmp:$PATH" sh mame-run.sh

RTC=nsc PATH="$tmp:$PATH" sh mame-run.sh
for card in thclock tm2ho; do
    for slot in 1 2 3 4 5 6 7; do
        RTC="$card" RTC_SLOT="$slot" PATH="$tmp:$PATH" sh mame-run.sh
    done
done
DISKII=1 PATH="$tmp:$PATH" sh mame-run.sh
DISKII=2 PATH="$tmp:$PATH" sh mame-run.sh
APPLEMOUSE=1 PATH="$tmp:$PATH" sh mame-run.sh
EVENTTIMER=mouse MOUSE_HZ=50 PATH="$tmp:$PATH" sh mame-run.sh
EVENTTIMER=mouse MOUSE_HZ=60 MOCKINGBOARD=0 PATH="$tmp:$PATH" sh mame-run.sh
for invalid in DISKII=1 RTC_SLOT=6 RTC_SLOT=7 MOUSE_HZ=55 EVENTTIMER=invalid; do
    if env APPLEMOUSE=1 "$invalid" PATH="$tmp:$PATH" sh mame-run.sh; then
        echo "Option invalide acceptée $invalid" >&2
        exit 1
    fi
    echo "Rejected $invalid"
done
