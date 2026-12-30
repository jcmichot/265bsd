# Banc V7 pour W5100 à 128 Kio

Le script démarre sur une copie en mémoire du disque et pilote le clavier de l’Apple //e émulé. Il vérifie la 0.27.39 par défaut. La référence 0.27.38 se sélectionne avec `--release 0.27.38`. Le test vérifie la version, la mémoire et le slot de la carte. Il ne modifie pas le fichier source. Après `sync`, il relit les fichiers V7 depuis l’image SmartPort et compare tous les octets aux originaux.

## Dépendances

Lancer depuis le dossier 265bsd avec Node.js, Python 3, UNFS3 0.11.0 (`unfsd` dans le PATH), Impacket 0.13.1 et pyftpdlib 2.2.0. Les deux derniers peuvent être installés dans un environnement virtuel. Utiliser les dépendances Apple2js de la 0.27.38 dans un répertoire `deps` contenant `apple/js`, `cpu/js` et `ts/lib/typescript.js`. L’option `--deps` permet de choisir ce répertoire. Les tests de développement ont utilisé Node.js 24 et TypeScript 5.7.3.

    python3 banc/run.py 265bsd-02738.po --release 0.27.38 --mode baseline --deps ../deps --csv base.csv
    python3 banc/run.py 265bsd-02739.po --deps ../deps --csv mounted.csv

L’option `--quick` limite les essais à 16 Kio et omet le contrôle final par fsck. L’option `--disk copie.po` conserve le disque de sortie. `TRACE=1` affiche les réponses des commandes et les statuts SMB2. Le test réserve temporairement des ports locaux, sans publication sur le LAN. Utiliser un compte sans privilèges et un répertoire temporaire dont le chemin est court.

## Ce que mesure le test

- Le même répertoire temporaire contient deux fichiers binaires pseudo-aléatoires de 16 et 32 Kio, une note et un sous-répertoire. UNFS3 l’exporte en NFSv3 (UDP, ports invités 20048 et 2049), Impacket en SMB2 anonyme sur le partage PUBLIC et pyftpdlib en FTP passif anonyme. Tous les serveurs sont en lecture seule sur 127.0.0.1. Les ports réels des services sont attribués dynamiquement.
- À chaque requête, le pont synchrone attend la réponse locale pendant que la CPU émulée est suspendue. La W5100 simulée présente les données par ses anneaux RX et TX de 2 Kio et le pilote invité effectue les transferts. Les segments TCP réels sont regroupés par le pont, qui peut mettre en attente un fichier FTP entier. Le test ne mesure ni le délai de réponse des serveurs, ni la latence Ethernet, ni les performances du matériel physique.
- Les cycles couvrent l’envoi de la commande au clavier, le chargement du programme, la lecture et l’écriture V7 jusqu’au retour du prompt. Le prompt est échantillonné toutes les 2 000 instructions. `sync` et `fsck` sont hors mesure. Les débits en Kio/s sont calculés pour 1 000 000 cycles/s, une exécution par ligne.
- En mode `baseline`, NFS utilise `nfs get` après montage sur /net. Le même mode permet de mesurer le remplacement de ce binaire. En mode `mounted`, les commandes de montage sont chronométrées à part. La première et la deuxième copie d’un même fichier par `cp` figurent sur deux lignes distinctes. En FTP, `wget` ouvre sa propre connexion et écrit directement sur V7.
- Les marqueurs `cold` et `warm` désignent l’ordre des copies. Vérifier les compteurs réseau avant de comparer des débits. Une copie servie intégralement depuis un cache n’est pas une mesure de transfert réseau. `NFS6` compte les appels READ, `NFS3` les LOOKUP, `SMB8` les READ y compris la détection éventuelle de fin de fichier et `RETR` les téléchargements FTP.

## Scénarios supplémentaires

L’option `--plan fichier.json` remplace la série par une liste de commandes. Le marqueur `@export` est remplacé par le chemin local du partage. Les champs `expect` et `absent` vérifient le texte retourné. Les champs `target` et `file` demandent une vérification intégrale du fichier créé à la racine de V7.

    [
      {"cmd":"nfs 127.0.0.1 20048 @export","expect":"NFS /net RO"},
      {"cmd":"nfs get /net/f16 /copie","expect":"NFS GET OK","file":"f16","target":"copie"}
    ]

## Série 0.27.39

Exécuter `sh banc/run-all.sh` après compilation. Les lignes `direct` de la série montée concernent les commandes autonomes `smb get`, `nfs get` et `wget`, en présence des deux montages. Le test complémentaire `direct.csv` reprend exactement la séquence de `base.csv` sur le disque final. Utiliser cette paire pour isoler le gain du nouveau client NFS. Les débits des fichiers courts ouverts par les éditeurs sont sans intérêt et ne sont pas repris dans la synthèse.

- `extra.json` contrôle les refus d’écriture et de double montage, la navigation, la réutilisation d’un emplacement et le démontage d’un volume occupé.
- `editor.json` teste vi, Nano, MicroEMACS et dd. Les chemins de sortie de vi et les plages de dd sont contrôlés après synchronisation.
- `brk/test.py` installe sur une copie de travail le programme de test des descripteurs et déplacements du curseur de fichier.
- L’option `--large` ajoute 48 fichiers et un binaire de 256 Kio au répertoire exporté. Chaque protocole doit parcourir plusieurs pages et parcourir quatre fenêtres de données. Le contrôle final compare 262 144 octets.
- `report.py` rassemble les mesures et vérifie que les copies à chaud ne génèrent aucune demande de données. Le champ `requetes_donnees` désigne READ pour SMB2 ou NFSv3, RETR pour FTP.

Les relevés de la version 0.27.39 sont dans `tests/release39/network/`. Son README détaille les scénarios, les dépendances, la vérification rsync et les essais à 2 Mio. Les fichiers de mesure historiques de la 0.27.38 dans `banc/` sont conservés à titre de référence.
