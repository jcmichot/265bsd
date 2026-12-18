#!/bin/sh
# Crée un lien privé sans modifier la table de routage par défaut.
# Refuse de reconfigurer un périphérique préexistant.
set -eu
[ "$(uname -s)" = FreeBSD ] || { echo "FreeBSD requis" >&2; exit 1; }
[ "$(id -u)" = 0 ] || { echo "Exécuter en root" >&2; exit 1; }
[ "$#" = 1 ] || { echo "Usage: sh tap65.sh utilisateur_mame" >&2; exit 1; }
uid=$(id -u "$1")
[ "$uid" -ne 0 ] || { echo "Choisir un utilisateur non privilégié" >&2; exit 1; }
if ifconfig tap65 >/dev/null 2>&1; then
    echo "tap65 existe, aucune modification" >&2
    exit 1
fi
ifconfig tap65 create
ifconfig tap65 inet 192.168.65.1/24 up
chown "$uid" /dev/tap65
chmod 600 /dev/tap65
ifconfig tap65
