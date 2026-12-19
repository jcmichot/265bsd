# BSD65 0.11.9 — Disk II

La ROM standard 16 secteurs est recherchée dans les slots 1 à 7, hors
contrôleur de démarrage. Deux unités par carte sont publiées, même vides.
Le numéro reste stable si une autre carte est ajoutée ou retirée.
Aucune disquette n’est nécessaire au démarrage.

## Apple2js

Charger une copie de 265bsd-025.po comme premier disque SmartPort, puis
la disquette ProDOS .po originale de 143360 octets dans le lecteur 2.
Le fichier boot/START.PO sert exclusivement au pont Lua de MAME.

    ls -la /dev
    mkdir /prodos
    mount -t prodos /dev/fds6d2 /prodos
    ls -la /prodos
    df -h
    umount /prodos

Si le répertoire existe déjà, omettre mkdir. Démonter avant tout
changement de disquette. Une image .po de 800 Kio ou plus chargée
dans le deuxième lecteur de cette interface reste sur /dev/hd2.

## MAME

    sh run.sh
    DISKII=1 sh run.sh
    DISKII=2 sh run.sh

La première commande conserve le profil habituel. La deuxième ajoute
une carte diskiing en slot 6. La troisième affecte les slots 5 et 6 au
Disk II et libère le slot 5 en désactivant Uthernet. Garder la carte
horloge en 4 et BOOTi en 7. Insérer les disquettes avec File Manager.
Le fichier prodos.po du pont Lua reste associé à /dev/hd2.

## Limites et validation

Lecture seule, 35 pistes, 16 secteurs de 256 octets, codage 6+2,
280 blocs ProDOS. Un seul montage secondaire à la fois, partagé
avec hd2. Aucun support du format 13 secteurs. En cas de lecteur vide
ou de lecture impossible, le pilote interrompt la recherche et renvoie
une erreur. Les entrées /dev désignent les positions sur le contrôleur.

Essais effectués avec le modèle Disk II d’Apple2js sous Node, quatre
images différentes et un fichier au bloc 279. Les options MAME ont été
vérifiées par capture des arguments. Le séquencement à la vitesse réelle
du Disk II reste expérimental, en particulier sur MAME diskiing et sur
Apple physique. Le modèle Apple2js employé avance à la lecture du registre.
Le pilote occupe la zone $7A00 à $7CFF et utilise $7D00 comme espace
temporaire. Le code est dans kernel-src/disk2.inc.
