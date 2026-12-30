# Vérification réseau de 2.65BSD 0.27.39

Chaque test démarre une copie du disque sur Apple2js avec Uthernet II W5100 en slot 2. Les serveurs résident sur la boucle locale de la machine hôte. Les débits mesurent les cycles du 65C02 ramenés à 1 MHz. Les délais de traitement des serveurs, de l’hôte et du réseau physique sont exclus du banc synchrone SMB, NFS et FTP. Le test rsync utilise une connexion TCP asynchrone et porte sur la compatibilité fonctionnelle.

## Exécution

Se placer à la racine du dossier 265bsd. Préparer les répertoires `apple`, `cpu` et `ts` comme indiqué dans `banc/README.md`, activer l’environnement Python et rendre `unfsd`, `rsync`, `node`, `cc65`, `ca65` et `ld65` accessibles dans le PATH. Utiliser un compte sans privilèges. Le fichier `banc/brk/test.py` n’installe son petit programme de contrôle que sur une copie de travail.

    export DEPS=/chemin/vers/deps
    export RESULTS=/chemin/vers/resultats
    sh banc/run-all.sh

Le dossier RESULTS est facultatif. Par défaut, les relevés sont écrits dans ce dossier de tests. La variable IMAGE permet de changer le chemin de `265bsd-02739.po`. REFERENCE permet de préciser un exemplaire de `265bsd-02738.po` pour refaire les mesures de référence. En son absence, le script réutilise le CSV de la 0.27.38. Le banc peut aussi lancer un seul scénario, par exemple `sh banc/run-all.sh compat`.

| Scénario | Mémoire | Contrôle |
|---|---:|---|
| reference | 128 Kio | Commandes directes NFS et FTP sur 0.27.38 |
| direct | 128 Kio | Même séquence sur 0.27.39 |
| mounted, mounted2m | 128 Kio et 2 Mio | Montage simultané SMB et NFS, accès par chemin, copies à froid et à chaud, commandes directes, FTP |
| compat | 128 Kio | Port mountd sur 892 et 20048, trois syntaxes, refus des alias de /bin et /lib |
| extra | 128 Kio | Refus d’écriture, montage déjà occupé, navigation, réutilisation d’un point de montage |
| editor | 128 Kio | vi, Nano, MicroEmacs et dd, contenu des copies V7 |
| brk, brk2m | 128 Kio et 2 Mio | stat, open, fstat, déplacements, données sur deux secteurs, EOF, fermeture, refus d’écriture |
| smb256, nfs256 | 128 Kio | Énumération sur plusieurs pages et copie de 256 Kio depuis chaque montage |
| large | 128 Kio | Commandes directes SMB, NFS et FTP avec 256 Kio |
| rsync, rsync2m | 128 Kio et 2 Mio | Démon rsync réel, cinq contrôles du contenu et des métadonnées du disque |

Les commandes de compatibilité utilisent un chemin temporaire propre à chaque essai. Le pont consigne et vérifie le port choisi par le client pour monter le volume et remplir le cache. Il traduit ensuite les ports invités 892 et 20048 vers le même port local attribué à mountd. Le test porte donc sur la syntaxe et les paquets émis par le client. Les refus de montage sur /bin/ et /./lib doivent survenir sans envoi réseau.

## Périmètre du test rsync

Le serveur rsync 3.5.0 annonce le protocole 32. Le client intégré négocie le protocole 29 et tire les données depuis un module anonyme en lecture seule. La suite lit la liste, copie un fichier binaire de 16 641 octets avec `--verify-disk --whole-file`, puis utilise `-rtp` sur trois fichiers dont un vide et un dans un sous-répertoire. Le deuxième passage ne demande aucune donnée. Une erreur volontaire dans un octet reçu doit faire échouer la vérification et préserver la copie antérieure. Les contrôles relisent les octets, les modes et les dates depuis le disque V7 synchronisé. Une modification des droits seule ne nécessite pas de retransfert.

La sélection récursive compare taille et date de modification. Le test modifie six octets sans changer la longueur ni la date. La copie locale reste alors inchangée. Après changement de date, seul le fichier modifié doit être transféré. Le client reçoit les fichiers sélectionnés en entier. La suite ne couvre ni envoi, ni transport SSH, ni authentification de module, ni suppression, ni synchronisation différentielle par blocs. Les sommes de contrôle rsync ne concernent pas les sessions SMB invitées.

## Dépendances du banc

Le test a été préparé sous Debian 13 amd64, Python 3.12.16 et Node.js 24.24.0. Les deux archives GitHub sur la branche main ont été vérifiées fichier par fichier par rapport aux sources utilisées. Pour retrouver le même contenu, extraire les révisions indiquées. Les conteneurs tar d’une extraction par identifiant de commit peuvent avoir une empreinte différente de celle d’une extraction par nom de branche.

| Dépendance | Révision ou version | SHA-256 de l’archive reçue |
|---|---|---|
| whscullin/apple2js | ee0aed25f73c69d0245e86a2a5fccb3324c3056c | c215fc102415f283d4bf3c0e8b68868bbe3bdbe124a214c04974951869f168de |
| whscullin/cpu6502 | dca469ab95e38a3fa1a63e95be2f65aa155dc86d | 06645147e2b6ef254bf9fc7eb8dd43b8eae50815eba9582d57cc7f656c67b350 |
| TypeScript npm | 5.7.3 | 80cfca1254bab8e81d639178e42d6406d856fba6e34cad60d1ab50ee6e5f7ebb |
| UNFS3 | 0.11.0 | 42ef63cd949b65a4ead30bee269703059a8c4269bef6aa1533215ad1c2a26d6f |
| Impacket, wheel Python | 0.13.1 | 3e5349c1209cdd3b90bff6f8b61c0d89aea0f3dbba6ad02ad254b9d3ef2301d0 |
| pyftpdlib, tar.gz | 2.2.0 | 4ba0642078792df63dd3b2e9c8f838f2a3ecf428c7518d5921c0530d53512acf |
| rsync, paquet Debian amd64 | 3.5.0+ds1-0+deb13u2 | ae4136280d73f307f0908d9aa8e0f05d94b9ad8c35124ba9b83cb994c2f337e8 |
