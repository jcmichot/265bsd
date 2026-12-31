#!/bin/sh
# À lancer depuis le répertoire extrait. Ne jamais lancer deux instances.
set -eu
cd "$(dirname "$0")"
if ! mkdir -m 700 .running; then
    echo "Session active ? Vérifier avant de supprimer .running." >&2
    exit 1
fi
# The lock doubles as a private BOOTi share for this session.
cleanup() {
    rm -f .running/START.PO .running/dd.err
    rmdir .running
}
trap cleanup EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
if [ ! -e work.po ]; then
    (set -C; cat 265bsd-02750.po >work.po)
fi
if [ ! -w work.po ]; then
    echo "work.po non inscriptible" >&2
    exit 1
fi
# Refuser les alias du disque système avant toute ouverture en écriture.
for media in prodos.po hd[3-9].po fds[1-7]d[12].po; do
    [ -e "$media" ] || continue
    if [ ! -f "$media" ] || [ -L "$media" ] || [ "$(find "$media" -links +1 -print)" ]; then
        echo "Image secondaire non indépendante : $media" >&2
        exit 1
    fi
done
# La carte d’origine utilise les seize ports du slot 5. Conserver
# le profil précédent quand la variable UTHERNET vaut 0.
if [ "${DISKII:-0}" = 2 ]; then UTHERNET=0; fi
case "${UTHERNET:-1}" in
    1) set -- -sl5 uthernet ;;
    0) set -- ;;
    *) echo "UTHERNET doit valoir 0 ou 1" >&2; exit 2 ;;
esac
# La No-Slot Clock est intégrée à la machine apple2ee de MAME.
rtc=${RTC:-tm2ho}
slot=${RTC_SLOT:-4}
sl2=twarp
sl4=''
sl6=''
sl7=booti
BSD65_BOOT_SLOT=7
case "$rtc" in
    nsc) slot=0 ;;
    tm2ho|thclock) ;;
    *) echo "RTC doit valoir tm2ho, thclock ou nsc" >&2; exit 2 ;;
esac
case "$slot" in
    0) [ "$rtc" = nsc ] || exit 2 ;;
    1|3) set -- "-sl$slot" "$rtc" "$@" ;;
    2) sl2=$rtc ;;
    4) sl4=$rtc ;;
    5) set -- -sl5 "$rtc" ;;
    6) sl6=$rtc ;;
    7) sl6=booti; sl7=$rtc; BSD65_BOOT_SLOT=6 ;;
    *) echo "RTC_SLOT doit valoir de 1 à 7" >&2; exit 2 ;;
esac
# Cartes Disk II optionnelles. Préserver le profil par défaut.
case "${DISKII:-0}" in
    0) ;;
    1|2)
        [ -z "$sl6" ] || { echo "Slot 6 occupé" >&2; exit 2; }
        sl6=diskiing
        if [ "$DISKII" = 2 ]; then
            [ "$slot" != 5 ] || { echo "Slot 5 occupé" >&2; exit 2; }
            set -- -sl5 diskiing "$@"
        fi ;;
    *) echo "DISKII doit valoir 0, 1 ou 2" >&2; exit 2 ;;
esac
# Priorité à une horloge explicitement placée en slot 1.
# The two audio cards share slot 1 in the standard profile.
case "${PHASOR:-0}" in
    1) [ "$slot" != 1 ] || { echo "Slot 1 reserved for RTC" >&2; exit 2; }
       set -- -sl1 phasor "$@" ;;
    0) case "${MOCKINGBOARD:-1}" in
        1) if [ "$slot" != 1 ]; then set -- -sl1 mockingboard "$@"; fi ;;
        0) set -- "$@" ;;
        *) echo "MOCKINGBOARD doit valoir 0 ou 1" >&2; exit 2 ;;
       esac ;;
    *) echo "PHASOR must be 0 or 1" >&2; exit 2 ;;
esac
# La souris est optionnelle pour préserver les configurations sans a2mouse.zip.
EVENTTIMER=${EVENTTIMER:-auto}
MOUSE_HZ=${MOUSE_HZ:-60}
case "$EVENTTIMER" in
    auto|tm|tc|via|poll) ;;
    mouse) APPLEMOUSE=${APPLEMOUSE:-1} ;;
    *) echo "EVENTTIMER invalide" >&2; exit 2 ;;
esac
case "$MOUSE_HZ" in 50|60) ;; *) echo "MOUSE_HZ doit valoir 50 ou 60" >&2; exit 2 ;; esac
case "${APPLEMOUSE:-0}" in
    0) [ "$EVENTTIMER" != mouse ] || { echo "AppleMouse requise" >&2; exit 2; } ;;
    1) [ -z "$sl6" ] || { echo "Slot 6 occupé" >&2; exit 2; }
       sl6=mouse ;;
    *) echo "APPLEMOUSE doit valoir 0 ou 1" >&2; exit 2 ;;
esac
export EVENTTIMER MOUSE_HZ
export BSD65_BOOT_SLOT
aux=rw3
if [ "${BSD65_NATIVE:-0}" = 1 ]; then sl2=""; aux=ext80; fi
if [ -n "${BSD65_NETLAB:-}" ] || [ "${BSD65_CS8900:-0}" = 1 ]; then
    [ "$slot" != 2 ] || { echo "Slot 2 reserved for W5100"; exit 1; }
    sl2=""
    aux=ext80
fi
sh tools/makeboot.sh work.po "$PWD/.running"
"${MAME:-mame}" apple2ee -rompath "${ROMDIR:-/home/vm/a2/roms}" -window -nomaximize -resolution 960x720 \
    -aux "$aux" -sl2 "$sl2" -sl4 "$sl4" -sl6 "$sl6" -sl7 "$sl7" "$@" -verbose -share_directory "$PWD/.running" \
    -autoboot_delay 1 -autoboot_script "$PWD/tools/mame/block.lua"
