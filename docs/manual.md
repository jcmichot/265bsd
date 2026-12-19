# BSD65 0.25 · Manuel de la console Apple //e

Voir [Disk II](DISKII.md) pour les disquettes de 140 Kio, les slots et les tests Apple2js.

Les lignes de commande sont destinées à l'invite #. Les crochets indiquent un argument facultatif, les points de suspension une répétition. Dans la commande de test [ ], les crochets sont littéraux. Les programmes de la distribution se trouvent dans /bin et /usr/bin. Le chargeur des tâches effectue sa recherche dans ces deux répertoires puis dans le répertoire courant. Pour lever toute ambiguïté, employer ./prog ou /bin/ls. Le répartiteur convertit le nom de commande en minuscules. Conserver la casse des arguments et des noms de fichiers. Le disque V7 accepte 14 caractères par composante. Le répertoire /ram disparaît au redémarrage.

## Vérifications rapides

    uname
    sysctl kern.maxproc
    systat -banks -1
    ls -l /bin | less
    ls -l /usr/bin
    produce | consume
    proctest
    swap

La table des PID admet de 4 à 64 entrées selon les banques auxiliaires de 64 Kio. Sur une machine de 128 Kio, la RAM auxiliaire et le swap permettent quatre emplacements. Avec 16 banques auxiliaires, la capacité passe à 16. Avec 64 banques, elle atteint le plafond de 64. Dans le test proctest, OK indique que le test a rempli la table et contrôlé sa limite. Les commandes de premier plan à appel synchrone ne font pas partie de cette table.

Depuis la 0.12, echo, pwd, uname, size, cp, sleep et more (également accessible par less) sont des programmes relogeables ordonnancés avec PID. Plusieurs commandes simples peuvent coexister. Chaque processus peut être signalé avec kill ou killall. Les tâches du groupe progressent au prompt et lors de l’exécution des programmes BRK. En 0.16.0, mem, ticks et clear utilisent aussi cette interface. Les commandes vi, ed, ls, find, du, dd, od, hd et tar peuvent céder la main aux tâches de fond hors des accès au système de fichiers, sans redirection. Elles restent au premier plan.

Toutes les images exécutables utilisent un en-tête a.out 0407 adapté au 65C02. Les programmes locaux issus de versions antérieures à la 0.11.0 doivent être reconstruits. Les formats internes, les limites et la méthode de compilation croisée sont décrits dans le README des sources ou SYSTEM.md du kit MAME.

Le shell de console développe $$ en son PID courant et $! en PID du dernier lancement de fond. Le script /etc/rc est lu au démarrage. Pour le message de bienvenue, utiliser cat /etc/motd.

## Programmes déplacés dans /usr/bin

Les noms courts restent utilisables. Il faut remplacer les chemins absolus historiques dans les scripts. Tous ces programmes se lancent sans argument.

| Appel | Fonction |
|---|---|
| `hello` | Vérifie le chargement depuis le disque et écrit un message. |
| `fork` | Lance un fils puis affiche des repères indiquant l'ordre d'exécution. |
| `spawn` | Teste fork, le remplacement du fils par hello et l'attente de sa fin. |
| `proctest` | Contrôle les tubes, la limite de processus, les signaux, wait, dup et le repositionnement. |
| `produce`, `consume` | Envoie 16 blocs de 128 octets puis contrôle les 2048 octets et la fin du tube. Employés ensemble avec produce &#124; consume. |
| `sigwatch` | Attend un signal. Essayer sigwatch &, relever le PID dans ps, puis employer kill -USR1 suivi du PID et terminer avec wait. |
| `writer`, `upper` | Producteur et conversion en majuscules de la démonstration historique, lancés ensemble par pipe sans argument. |

## Premier programme entièrement construit sur la machine

Utiliser un répertoire neuf et insérer les lignes séparément. Les apostrophes protègent les caractères $ et le point-virgule jusqu'à la lecture par make.

```sh
cd /tmp
echo '#include <stdio.h>' > t.c
echo 'f(x) int x; {return x*2;}' >> t.c
echo 'int main(){printf("value=%d\n",f(21));return 0;}' >> t.c
echo 'all: prog ; ./prog' > Makefile
echo 'prog: t.c ; $(CC) -o $@ $<' >> Makefile
make -n
make
nm prog
find /tmp -name prog -ls
ar r pack.a prog t.c
nm pack.a
tar cf pack.tar prog t.c Makefile
tar tvf pack.tar
mkdir sub
cd sub
tar xf ../pack.tar
./prog
```

Le résultat attendu est **value=42** lors de make puis après extraction. Pour examiner le code, ouvrir t.c dans vi. Pour reconstruire sans tenir compte des dates, lancer make -B. Pour une compilation isolée, employer cc t.c puis ./a.out.

## Développement

| Appel | Comportement |
|---|---|
| `cc [-E ou -S ou -c] [-o sortie] source.c` | Lien physique vers /bin/pcc. Compilation K&R et production de code 65C02. Voir man pcc. |
| `c4 [-b ou -E ou -S ou -c] [-Dnom=valeur] [-O] [-o sortie] source.c` | Compile un seul fichier sur le 65C02. La sortie par défaut est a.out. Le mode normal génère des instructions 65C02 et intègre les routines de calcul. -b encapsule le bytecode dans a.out et lance /lib/c4rt. Sortie sur V7. Le mode natif peut remplacer une sortie N65 reconnue. Le mode -b exige une destination libre. |
| `as source sortie`, `as -o sortie.o source.s` | Assembleur 65C02 en deux passes. La forme historique ajoute JMP $0306. La forme -o produit un objet à lier. Destination libre. |
| `cpp [-Dnom=valeur] [-o sortie] source.c` | Prétraitement en mode texte. #include, #define simple, #undef, #ifdef, #ifndef, #else, #endif. |
| `osplit fichier.o prefixe [octets]` | Découpe un objet 0407 de texte seul aux symboles globaux. Limite de 12288 octets par défaut, 16384 maximum. Produit prefixe00.o, prefixe01.o, etc. Rejette les références locales entre morceaux. |
| `bld -o sortie [-g plan] module.o ... [-r commun.o ...] [-lc]` | Lie les fonctions dans des banques et installe les données partagées et les routines résidentes après -r. Entrée _main ou _program. Utiliser -p au lieu de -o uniquement pour le frontal sans générateur récursif. Le plan contient un symbole et sa taille en octets par ligne. Le préfixe + réserve une constante au dernier module. Limites de 12 Kio par module et 4 Kio résidents, RAMWorks obligatoire. |
| `ld [-s] [-M ou -X] [-o sortie] fichier.o ... [-lc]` | Lie les objets et archives V7 dans l'ordre indiqué. -lc recherche /lib/libc.a. -s omet les symboles. -M lie un module à $A800 ou $A400 (7168 octets). -X crée un programme appelable à $8000 avec saut vers _main (16381 octets hors saut), sans crt0. Sortie libre, a.out par défaut. |
| `strip fichier ...` | Retire les symboles N65 des exécutables locaux à lien unique. Conserve une copie de secours pendant le remplacement. |
| `pcc [-S ou -c] [-o sortie] source.c` | Sous-ensemble expérimental K&R, grammaire V7. Paramètres multiples, structures, unions, typedef, macros, long, float et double partiels. Le texte expansé est paginé sur RAMWorks ou sous /tmp. Exemples sous /usr/src/pcc, sources V7 sous /usr/src/v7. -S produit du 65C02, -c un objet. Lien automatique avec crt0.o et libc.a par défaut. |
| `pcc1`, `pcc16`, `pccg16`, `pccpack`, `pccx`, `pccw`, `pcc2` | Passes internes de pcc. Analyse LR puis génération de code 65C02. Pour reconstruire /lib/pccflow dans un repertoire vide, make -f /usr/src/pcc/Makefile. |
| `cc1`, `cgen` | Passes internes appelées par c4, sans interface autonome. |
| `make [-nsqB] [-f fichier] [nom=valeur ...] [cible ...]` | Lit makefile puis à défaut Makefile. -f choisit le fichier. Sans cible, traite la première règle. -n affiche le plan, -s le masque, -q ne lance rien et renvoie 1 si une reconstruction est prévue, -B force la reconstruction. |
| `nm [-gnopru] [fichier ...]` | Lit les symboles globaux N65 seuls ou dans une archive ar V7. Par défaut a.out, tri par nom. -n trie par adresse, -r inverse le tri, -p conserve l'ordre, -o préfixe, -g conserve les globaux, -u sélectionne les indéfinis (aucun dans ces images liées). T désigne du code et D des données. Noms limités à 12 caractères. |
| `ranlib archive ...` | Reconstruit l’index __.SYMDEF des archives a.out BSD65. 256 symboles au maximum. ld lit cet index ou parcourt une archive non indexée. |
| `ar opération[cvs] archive [membre ...]` | r ajoute ou remplace, q ajoute en fin, d supprime, t liste, p affiche le contenu, x extrait. v détaille, c est accepté pour compatibilité, s lance ranlib après écriture. Tiret facultatif. Pour t, p et x, sans nom, tous les membres sont sélectionnés. Format binaire V7 PDP-11, noms de 14 caractères. Extraction dans le répertoire courant avec noms libres. |
| `tar opération[v]f archive [chemin ...]` | c crée une archive neuve et descend les répertoires, t liste, x extrait. f désigne le fichier obligatoire, v détaille. Tiret facultatif. Employer des chemins relatifs et un répertoire vide pour extraire. Contrôle de somme, refus des remontées .. et des fichiers existants. Format V7 en blocs de 512 octets, sans compression, liens spéciaux ni restitution complète des propriétaires et dates. |

### Syntaxe de make

Une règle porte sur une cible unique. Après `cible: dépendances`, placer les commandes sur des lignes indentées ou la première après un point-virgule. # introduit un commentaire. Les variables acceptent `NOM=valeur`, `$(NOM)`, `${NOM}` et `$x`. CC vaut cc et AS vaut as. Dans une recette, $@ désigne la cible, $< la première dépendance, $* le nom sans suffixe, $$ un dollar. @ en début de recette masque son affichage. Si t.c existe, make t peut produire t sans règle explicite.

Le parcours récursif de doname est adapté de V7. L'analyseur et le lancement ont été réécrits. Une recette lance une commande simple par ligne. Éviter les tubes, les redirections, les sous-make et les constructions complexes du shell. Les dates absentes peuvent entraîner une reconstruction systématique. Limites de 2048 octets pour le fichier, 24 règles, 16 variables, profondeur 7 sous la racine, 36 lignes de recette, 24 commandes planifiées et 149 caractères par commande développée.

### Sous-ensemble de C

Le frontal de /bin/c4 dérive de C4. /lib/c65 transforme la représentation intermédiaire en code machine 65C02, avec appels et retours natifs. /lib/crt65 fournit le bloc initial intégré de 6 Kio avec les données. Le programme peut s'exécuter sans le moteur C4. Ce format nécessite l'interface BSD65 et se lance au premier plan. La table N65 en fin de fichier est destinée à nm.

Entiers et adresses sur 16 bits, char, pointeurs, fonctions, variables locales déclarées en tête, if, else, while et return. Les inclusions initiales stdio.h et stdlib.h fournissent puts, putchar et abs. printf accepte %d, %u, %c, %s et %%. Autres primitives disponibles pour memset, memcmp et exit. Pas de structures, flottants, for, préprocesseur général, allocation dynamique ni stdio sur fichiers. Le source après inclusion tient dans 1534 octets. Les 40 symboles incluent les mots réservés. La représentation intermédiaire tient dans moins de 1 Kio de code. La profondeur d'appels natifs est limitée à 24. Aucun isolement mémoire. Tester uniquement du code de confiance sur une copie de disque.

Les options -E, -S et -c donnent le texte prétraité, la source assembleur et le fichier objet. c4 -o prog a.o b.o appelle ld. Le noyau reste construit avec cc65.

## Bourne et Bash

| Appel | Comportement |
|---|---|
| `sh`, `sh -c 'commandes'`, `sh fichier [arg ...]` | Sélectionne le mode Bourne, exécute une chaîne ou lit un script. /bin/sh est le module du shell adapté au 65C02. L'appel ne crée pas un nouveau processus Unix indépendant. |
| `bash [--version]`, `bash -c 'commandes'`, `bash fichier [arg ...]` | Port partiel 1.14.7. bash seul ouvre le mode interactif. sh revient au mode Bourne. Pas de second Bash imbriqué, de Readline ni de .bashrc automatique. |
| `history`, `history -c` | Affiche ou efface les 24 commandes de la session sh et bash. Flèches ou Ctrl-P/N pour rappeler, Ctrl-B/F pour déplacer, Ctrl-A/E début et fin. DEL efface avant, Ctrl-D quitte sur ligne vide et efface après le curseur sinon, Ctrl-W le mot précédent, Ctrl-X le préfixe, TAB complète une commande ou un chemin, Ctrl-O ou Ctrl-K coupe le suffixe (en fin de ligne sur Apple II, Ctrl-K rappelle la commande précédente), Ctrl-L rafraîchit. |
| `alias [nom='texte']`, `unalias nom` | Mode Bash. Cinq alias simples de 62 caractères utiles chacun. Deux fonctions simples de 110 octets chacune, sans récursion. |
| `. fichier [arg ...]`, `eval texte` | Lit un script ou développe une chaîne avant interprétation. À employer en début de ligne. |
| `cd [répertoire]`, `chdir [répertoire]` | Change le répertoire courant. Sans argument, revient à /. |
| `pwd` | Affiche le répertoire courant. |
| `set`, `set -x`, `set +x`, `set -u`, `set +u` | Liste les variables. -x active la trace et -u rend les paramètres absents fautifs. + désactive l'option correspondante. |
| `set -- [arg ...]`, `shift` | Définit ou décale les neuf paramètres positionnels au maximum. |
| `export nom=valeur`, `unset nom` | Affecte ou retire une variable. Héritage simplifié sans gestion complète des attributs Unix. |
| `read [nom ...] < fichier` | Affecte les champs lus aux variables. |
| `exec commande [arg ...]` | Exécute la commande dans le modèle de lancement du shell. |
| `trap 'commande' INT`, `trap - 2` | Intercepte l'interruption ou enlève le gestionnaire. Seul INT ou 2 est géré ici. |
| `break`, `continue` | Quitte la boucle ou passe à son tour suivant. |
| `exit [code]`, `return [code]` | Termine la séquence ou la fonction. Par défaut, reprend le dernier état. Pour arrêter la machine, voir halt. |
| `true`, `:`, `false` | Succès pour les deux premiers, échec pour le dernier. |
| `test expression`, `[ expression ]` | Teste une condition. Espaces obligatoires autour des crochets. Le succès vaut zéro. |
| `let 'expression'` | Évalue une expression entière, avec parenthèses et priorités arithmétiques. |
| `expr gauche opérateur droite` | Une opération parmi +, -, *, /, %, =, <, >. Protéger les métacaractères par des apostrophes. |

Les constructions simples comprennent if/then/elif/else/fi, for/in/do/done, while, until, case/in/esac, les groupes entre parenthèses, les listes séparées par ;, &&, ||, le tube |, l'arrière-plan &, les redirections <, >, >> et les documents <<. Utiliser les apostrophes pour les motifs littéraux. Exemples de paramètres et substitutions utiles : `$0`, `$1` à `$9`, `$#`, `$?`, `$nom`, `${nom}` et `$(commande)`. Les citations et le passage des arguments à certains exécutables diffèrent d'un Unix actuel. Privilégier des noms sans espaces.

Pour test, -e ou -a vérifie l'existence, -f un fichier, -d un répertoire, -s une taille non nulle, -r, -w et -x les bits de mode. -n et -z testent une chaîne non vide ou vide. Pour les chaînes, employer = ou !=. Pour les entiers, employer -eq, -ne, -lt, -le, -gt ou -ge. Combiner avec !, -a et -o. Les dates dépendent des inodes disponibles.

Une saisie tient dans 155 caractères utiles. Une unité de script tient dans 1023 octets, avec 94 mots et 47 nœuds. Le shell garde 24 variables de 46 caractères cumulés par paire nom et valeur. Une substitution de commande est limitée à 159 octets. 

### Tubes de processus en 0.11.6

Si la table est vide, pour deux commandes simples compatibles avec les appels système BRK, le shell lance deux tâches avec leurs arguments. Le producteur écrit sur le descripteur 1 et le lecteur reçoit les données sur le descripteur 0. Un tampon circulaire de 128 octets régule le débit. Le processus bloqué reprend dès que le tampon contient des données ou retrouve de la place. Le statut de la commande de droite décide de la suite avec `&&` et `||`.

    mkfile /tmp/big 96
    cat /tmp/big | wc -c
    cat /tmp/big | wc -l

Sur un disque où /tmp/big est absent, mkfile écrit 49 152 octets et place le numéro de chaque bloc dans son dernier octet. Le résultat attendu est 49152 puis 1, car seul le bloc 10 contient un saut de ligne. Aucune copie complète du flux ne passe par le swap. Les sauvegardes des processus peuvent encore utiliser le disque sur 128 Kio. Un garde-fou de 16 384 tours de l’ordonnanceur limite les traitements très longs.

Les commandes de 16 Kio comme `ls`, les redirections explicites, les chemins virtuels /net, certains formats printf et les substitutions de commande conservent leur traitement antérieur. Les chaînes de trois commandes ou plus peuvent encore matérialiser un résultat intermédiaire.

Les tubes intermédiaires conservent jusqu’à 768 octets en RAM. Au-delà, les 256 premiers octets restent en mémoire et les pages suivantes passent par le swap. Chaque étape matérialisée accepte au maximum 48 896 octets (256 + 95 × 512). Le shell termine le producteur avant de lancer le filtre. Si le volume est en lecture seule ou si la capacité est dépassée, la création du tube long échoue avec `cannot make pipe`. Les données temporaires peuvent subsister dans le swap. Les tubes natifs entre deux processus et la pagination directe vers `less` ou `more` sans argument échappent à ce plafond.

### Diagnostics

La section « error messages » de msg.c fournit 24 chaînes. Le shell les écrit sur la console en dehors des redirections ordinaires. Un script peut préfixer le diagnostic par son nom. Les conditions propres à des fonctions absentes comme le mode restreint ou les fichiers core n'ont pas d'événement correspondant sur BSD65.

| Message | Interprétation |
|---|---|
| `not found`, `cannot execute`, `too big` | Nom introuvable, fichier inexécutable ou image trop grande. |
| `bad directory`, `cannot open`, `cannot create` | Vérifier le chemin, le volume, les droits et la place libre. |
| `syntax error`, `bad substitution`, `bad option(s)` | Contrôler les délimiteurs, paramètres et options. |
| `bad number`, `cannot shift`, `bad trap` | Valeur numérique incorrecte, liste vide ou signal non pris en charge par trap. |
| `parameter not set`, `is read only`, `is not an identifier` | Paramètre absent sous -u, variable protégée ou nom incorrect. |
| `no space`, `arg list too long` | Capacité d'un tampon ou de la liste d'arguments dépassée. |
| `illegal io`, `bad file number`, `cannot make pipe` | Erreur d'entrée-sortie, de descripteur ou de tube. |
| `restricted`, `text busy`, ` - core dumped`, `you have mail` | Chaînes historiques conservées, sans service complet associé. |

## Fichiers et parcours

| Appel | Comportement |
|---|---|
| `ls [-1CFacdfiglrstu] [chemin ...]` | -1 une entrée par ligne, -C colonnes, -F suffixes / et *, -a inclut les noms cachés, -d décrit le répertoire, -f privilégie l'ordre du disque, -l détaille, -g indique le groupe, -i l'inode, -s les blocs, -r inverse le tri, -t trie par date, -u prend le dernier accès et -c la modification d'inode. Dates parfois absentes. Limite de 224 entrées. Exemples pratiques avec ls -la et ls -FC /bin. |
| `find chemin ... [expression]` | Parcours des volumes V7. Sans action explicite, affiche les chemins sélectionnés. Voir ci-dessous. |
| `du [-a] [-s] [chemin ...]` | Blocs logiques de 512 octets par répertoire. -a inclut les fichiers, -s ne donne que les totaux. Déduplique les liens physiques, exclut les blocs indirects. |
| `newfs [-F] /dev/hdN`, `newfs [-F] /dev/fdsNdN` | Aperçu par défaut. -F détruit le contenu du support secondaire pour créer un volume de données V7. Démonter le volume secondaire avant usage. |
| `df [-hi] [path ...]` | Espace V7 utilisé et libre. -h utilise des unités lisibles, -i indique aussi les inodes, -hi combine les deux. |
| `mkdir nom`, `rmdir nom` | Crée ou supprime un répertoire vide. Un nom par appel. |
| `touch fichier ...` | Crée les fichiers manquants. Ne pas compter sur une mise à jour des dates sans horloge. |
| `cp source destination`, `mv source destination` | Copie ou déplace un fichier vers un nom libre. mv repose sur un lien physique dans le même volume. |
| `ln source destination` | Crée un lien physique. Les liens symboliques sont absents. |
| `rm fichier` | Retire un nom de fichier, sans récursion. |
| `basename chemin [suffixe]`, `dirname chemin` | Renvoie la dernière composante, éventuellement sans suffixe, ou le dossier parent. |
| `size [-A] fichier` | Longueur en octets. Avec -A, tailles des sections a.out. |
| `mkfile fichier blocs` | Crée un fichier de test rempli par blocs de 512 octets. Entre 1 et 65090 blocs, dans la limite de la place libre. |
| `write fichier texte`, `append fichier texte` | Écrit ou ajoute une ligne terminée par un retour à la ligne. write remplace le contenu. |
| `save texte` | Écrit une ligne dans le fichier note du répertoire courant. |
| `cmp fichier1 fichier2` | Compare les contenus. Code de retour nul si identiques. |
| `sha1 [-q] [file ...]` | SHA-1 hexadécimal. -q omet le nom. Sans fichier ou avec - lit le tube. |
| `sha256 [-q] [file ...]` | SHA-256 hexadécimal. -q omet le nom. Sans fichier ou avec - lit le tube. |
| `cksum [file ...]` | CRC POSIX, nombre d’octets puis nom. Sans fichier ou avec - lit le tube. |
| `sum [fichier ...]` | Somme de contrôle V7 et nombre de blocs de 512 octets. - lit l'entrée standard. |

### find

```sh
find /tmp -ls
find /bin -type f -perm -111 -ls
find /usr /tmp '(' -name '*.h' -o -name '*.c' ')' -print
find /tmp ! -type d -size +4 -links 1 -ls
```

- **Actions** — -print affiche le chemin. -ls affiche inode, blocs, mode, liens, UID, GID, octets, date disponible ou tiret et chemin. C'est une extension de BSD65 au find V7.
- **Nom et nature** — -name motif accepte *, ? et les classes entre crochets. Un nom caché exige un point initial dans le motif. -type f, d, b ou c sélectionne les fichiers, répertoires, périphériques blocs ou caractères.
- **Métadonnées** — -inum n, -links n et -size n comparent l'inode, le nombre de liens et la taille en blocs de 512 octets. +n signifie strictement plus et -n strictement moins. -perm 644 vérifie le mode, -perm -111 impose la présence des bits. -user et -group acceptent un numéro ou root. -newer fichier compare les dates d'inodes.
- **Logique** — ! inverse le test suivant. -a, également implicite, est prioritaire sur -o. Protéger les parenthèses. Les actions s'exécutent au cours de l'évaluation.
- **Limites** — 24 niveaux, chemins de 199 caractères, 24 mots d'expression. Pas de -exec, -ok ou -cpio.

## Texte et éditeurs

| Appel | Comportement |
|---|---|
| `echo [-n] [texte ...]` | Sépare les arguments par des espaces. -n omet le retour final. |
| `printf format [valeur ...]` | Formats %s, %d, %c, %% et échappements \n et \t. Protéger le format par des apostrophes. |
| `cat [-u] [fichier ...]` | Concatène les fichiers. - ou absence de fichier pour l'entrée standard. -u est accepté, le flux est déjà direct. |
| `more [fichier ...]`, `less [fichier ...]` | Les formes ls -l /bin &#124; less et ls -l /bin &#124; more paginent directement à la production, par groupes de 22 lignes. Espace avance d'une page, Entrée d'une ligne, q quitte. less est un lien physique vers more, sans défilement arrière. |
| `wc [-lwc] [fichier ...]` | Compte lignes, mots et octets. Les lettres indiquent les compteurs à afficher. |
| `grep pattern [file ...]`, `egrep pattern [file ...]` | V7 basic or extended regular expressions. Use fgrep for literal text. |
| `head [fichier]`, `tail [fichier]` | Dix premières ou dix dernières lignes. Limite de 511 caractères par ligne. |
| `tee fichier` | Copie l'entrée vers la sortie standard et le fichier. |
| `sort [-r ou -u] [fichier]` | Trie les lignes. Choisir -r pour inverser ou -u pour supprimer les doublons. |
| `uniq [fichier]` | Élimine les lignes identiques consécutives. Pour des doublons dispersés, trier d'abord. |
| `cut [-dX] [-fN] [fichier]` | Choisit le champ N, à partir de 1. X est le séparateur. Exemple avec cut -d: -f1. |
| `tr jeu1 jeu2 [fichier]` | Remplace des caractères. Essayer tr a-z A-Z. |
| `nl [fichier]`, `rev [fichier]`, `tac [fichier]` | Numérote les lignes, inverse les caractères de chaque ligne ou inverse l'ordre des lignes. |
| `sed [-ng] [-e script] [-f file] [input ...]` | V7 stream editor. See man sed for commands, expressions and limits. |
| `vi fichier` | Éditeur plein écran. Text capacity 65536 bytes, including line endings. RAMWorks with swap fallback. |
| `ed fichier` | Éditeur ligne par ligne avec le même tampon de texte. |

Les petits filtres qui chargent tout le texte, dont sort et tac, ont une limite de 4095 octets et 255 lignes. Pour un gros fichier, choisir une commande de flux et passer le nom en argument.

Dans **vi**, h, j, k, l déplacent le curseur, 0 et $ vont aux extrémités, w et b changent de mot, gg et G vont au début et à la fin. i, I, a, A passent en insertion, o et O ouvrent une ligne. Échap revient en mode commande. x supprime un caractère, r le remplace, D efface la fin de ligne, C la change, J joint deux lignes. yy copie une ligne, dd la coupe, p la colle, u annule. /texte recherche, n poursuit. Utiliser :N avec un numéro pour aller à une ligne. :s/a/b/ remplace sur la ligne et :%s/a/b/ sur le texte. :w écrit, :w nom enregistre sous un nom, :wq, :x ou ZZ enregistrent et quittent. :q quitte et :q! abandonne les changements. Valider chaque commande commençant par deux-points avec Entrée.

Dans **ed**, une adresse peut être un numéro, . pour la ligne courante ou $ pour la dernière. Séparer deux adresses par une virgule. 1,$p affiche le texte, n numérote, = indique un numéro. a ajoute après, i insère avant, c change, d supprime et u annule. Terminer la saisie par un point seul. w écrit, q quitte et Q abandonne.

## Tâches, signaux et temps

| Appel | Comportement |
|---|---|
| `run programme [arg ...]` | Lance explicitement un programme au premier plan. |
| `start programme [arg ...]` | Lance une tâche avec ses arguments, par exemple sleep 60 &. Les redirections en arrière-plan ne sont pas prises en charge. Les commandes à appel synchrone ne peuvent pas être lancées en arrière-plan. |
| `pipe [producteur consommateur]` | Relie deux programmes compatibles par un tube du noyau. Sans argument, lance la démonstration. |
| `jobs`, `ps [aux]`, `ps -s` | jobs liste le groupe actif. ps affiche le noyau (0), init (1), le shell de console et les tâches de PID 8 à 254. Les PID 2 à 7 sont réservés. Les lignes de service partagent la pile noyau. -s détaille les signaux. |
| `fg`, `bg`, `wait` | Reprend le groupe au premier plan, en arrière-plan ou attend sa fin. Un groupe actif. Ctrl-Z suspend, Ctrl-C interrompt. |
| `kill [-signal] pid ...` | PID de 8 à 254, indépendants du nombre de tâches. Numéro BSD 0 à 31 ou nom, par exemple -TERM, -SIGUSR1, -INT, -KILL ou -CONT. Le signal 0 vérifie la cible. |
| `killall [-signal] nom ...` | Toutes les tâches actives dont le nom court correspond. Signal par défaut TERM. |
| `nice [-n valeur] programme [arg ...]` | Lance une tâche ordonnancée avec un quantum pondéré de -20 à 19. La forme nice -5 programme demande la valeur positive 5. |
| `renice valeur pid` | Modifie le quantum d'une tâche active. Effet en ordonnancement par IRQ. |
| `date [+%s]` | Relit l'horloge calendrier sélectionnée. Affiche l'heure UTC ou les secondes depuis l'époque Unix. |
| `sleep secondes` | Attend de 1 à 32767 secondes. Avec IRQ, la tâche reste en attente sans relecture répétée de son image. En polling le délai utilise le calendrier. Sans horloge, la commande échoue. |
| `uptime` | Une ligne avec heure, durée et charge sur 1, 5 et 15 minutes. Voir `systat -irq -1` pour le détail du timer. |
| `time commande [arg ...]` | Mesure une commande simple, par exemple time /bin/ls -la /tmp. real inclut le chargement. Sans IRQ, la ThunderClock mesure real à la seconde. Le pont MAME fournit des millisecondes. Seules les IRQ permettent de séparer user et sys. Les commandes exécutées en mode noyau sont comptées dans sys. Les tubes sont analysés par le shell avant time. |
| `ticks`, `clocktest` | Compteur 16 bits des ticks utilisateur (64 Hz au quantum normal) et essai de l'horloge, de la temporisation et de SIGALRM. |
| `benchmark [-r ou -i]` | Mesure mémoire, AUX, disque, V7, fork, exec et pipe. -i affiche la source active (dont AppleMouse II à 50 ou 60 Hz), compte les IRQ sur une seconde de temps noyau et estime les cycles des retours courts par seconde (hors changement de contexte, modèle Apple2js). -r omet le fichier temporaire /tmp/.bench65. Le swap peut toujours écrire. Lancer au repos depuis /. |

## Supervision, disques et console

| Appel | Comportement |
|---|---|
| `uname [-amnrsv]` | System identity. |
| `hostname [-s]`, `hostname name` | Read or change /etc/hostname. |
| `help`, `clear` | Aide courte, effacement de la console, version et plateforme. |
| `dmesg`, `cards`, `probe` | dmesg lit /var/log/messages en entier. cards affiche les cartes et les slots testés. probe relance la détection réseau. |
| `console`, `console apple80`, `console ultraterm` | Show the active driver or switch to Apple 80x24 or Videx 132x24. Use cards to check the ROM. The Apple keyboard remains active. console local selects apple80. |
| `console serial [cols rows]` | SSC 9600 8N1. VT100, 40 to 132 columns, 12 to 60 rows. Default 80x24. |
| `console telnet IPv4 port [cols rows]` | Configure W5100 with ifconfig first. Connect out to a trusted console peer. The peer controls the shell without encryption or authentication. Isolated networks only. NAWS can override the initial size. Return with console apple80. |
| `cards probe` | Relit les signatures ROM et relance les sondes réseau. Les sondes AppleMouse II, VIA et les essais IRQ sont ceux de l’amorçage. Les pilotes actifs de stockage et d'horloge restent inchangés. Les numéros entre crochets donnent les slots effectivement testés. Not found indique un test négatif, not probed un test non effectué. Le W5100 est prioritaire sur le CS8900A. |
| `mem`, `free`, `swap` | Capacité et banques, répartition de la mémoire, puis compteurs de sauvegarde RAM et disque. |
| `cache [off]` | Affiche les succès et défauts du cache. off le désactive pour la session. |
| `sysctl [-a ou clé]` | Toutes les valeurs ou une clé, par exemple sysctl kern.uptime ou sysctl hw.physmem. Lecture seule. |
| `systat [vue] [-1] [secondes [nombre]]` | Supervision interactive. Voir les vues ci-dessous. |
| `top [-b] [secondes [nombre]]` | Tâches classées par passages cumulés dans l'ordonnanceur. -b limite à un relevé. |
| `vmstat [secondes [nombre]]`, `iostat [secondes [nombre]]` | Mémoire et ordonnanceur ou entrées-sorties. Sans paramètres, un relevé. |
| `netstat` | État du W5100 et de ses sockets. |
| `mount [hd2]` | Liste les volumes ou attache le second disque V7 compatible en lecture seule sous /hd2. |
| `disk`, `diskerr` | Slot d'amorçage, taille et swap, puis dernière erreur de bloc et étape V7. |
| `diskcheck` | Écrit, relit puis restaure un bloc de test du swap. Utiliser au repos sur une copie. En cas d'échec, le disque peut passer en lecture seule. |
| `fsck [-n ou -y]` | Sans argument ou avec -n, contrôle seul. Avec -y, rattache les fichiers orphelins dans /lost+found. Lire les consignes du README avant réparation. |
| `sync` | Contrôle le superbloc hors cache et vide le flux du pont Lua. Ne garantit pas la vidange des caches matériels. |
| `reboot` | Synchronise puis appelle le RESET de la ROM. Annule en cas d'échec de sync. /ram et /tmp sont vidés au redémarrage. |
| `halt` | Arrête la boucle système. Terminer les tâches, sauvegarder et lancer sync avant halt. |

La vue systat -irq -1 donne les sources détectées, la cadence nominale, les interruptions reçues. cards affiche le quantum normal. Le mode AppleMouse II réserve la carte au timer VBL. sysctl hw.eventtimer donne 0 sans timer, 1 pour TimeMaster, 2 pour VIA, 3 pour ThunderClock et 4 pour AppleMouse II. hw.mouse indique le slot ou 0 en son absence.

Vues communes de systat, top, vmstat et iostat — -vmstat (v), -iostat (d), -irq (i), -banks (b), -netstat (n), -malloc (m). En mode interactif, p revient aux processus, + et - changent de page de banques ou de processus (16 par page), q ou Ctrl-C quitte. Intervalle de 1 à 60 secondes, nombre de 1 à 255. -1 ou -b force un relevé. Sans IRQ la charge CPU peut rester indisponible.

## Montages à la demande

| Appel | Fonction |
|---|---|
| `mount` | Liste les volumes actifs. Maximum 16 volumes secondaires. Les inodes secondaires accessibles vont de 1 à 1023. |
| `mount -a` | Lit /etc/fstab, puis /etc/mtab en l'absence de volume secondaire configuré. Voir man fstab. |
| `mount -t v7 /dev/hd3 /mnt` | Monter un volume de données V7 secondaire en lecture seule. |
| `mount -t v7 -o rw /dev/hd3 /home` | Monter un disque V7 inscriptible (1016 inodes maximum). |
| `mount -t prodos -o rw /dev/hd2 /pro` | Montage ProDOS en écriture pour write, append et copie. Montage en lecture seule par défaut. |
| `mount hd2` | Attache une seconde image V7 en lecture seule sous /hd2. |
| `mount -t nfs ip port_mountd /export` | Charge le client NFSv3/UDP sur demande, si la carte réseau est présente. Le point de montage est /net. |
| `mount nfs umount` | Détache /net. |
| `mount -t prodos hd2` | Valide le volume ProDOS de la seconde unité puis l'expose sous /pro en lecture seule. |
| `mount -t prodos /dev/hd2 /chemin` | Monte le disque sur un répertoire existant. |
| `umount /chemin`, `umount /dev/hd2` | Détache le volume secondaire. |
| `umount /pro` | Détache /pro. |

## ProDOS et périphériques de disque

Placer une image brute en ordre ProDOS, blocs de 512 octets, sous le nom prodos.po à côté de work.po avant de lancer MAME. Les conteneurs 2MG ne sont pas décodés. Le pont Lua ouvre prodos.po uniquement en lecture. Sur la machine réelle, hd2 désigne l'unité 2 du contrôleur de démarrage.

    ls -l /dev
    mkdir /pro
    mount -t prodos /dev/hd2 /pro
    mount
    df -h
    ls -la /pro
    cd /pro
    ls -FC
    pwd
    cd /
    umount /pro

Le répertoire V7 doit déjà exister. Ses fichiers restent sur disque et redeviennent visibles au démontage. Le point peut être imbriqué, par exemple /mnt/apple. Employer un chemin absolu de 45 caractères au maximum. Le raccourci historique mount -t prodos hd2 crée /pro si nécessaire. Jusqu’à 16 volumes secondaires peuvent être montés simultanément. Le noyau bloque le démontage si le répertoire courant se trouve sur le volume ou si un groupe de processus est actif. Les commandes dd, hd et od permettent la lecture brute des disques présents, de /dev/hd1 à /dev/hd9. Voir le README pour le nom des images.

Le noyau résout le montage par inode, y compris les sous-répertoires, les chemins relatifs, `.` et `..`. La commande df lit la bitmap du volume et omet les statistiques d'inodes V7 pour ProDOS. Les accès renvoient les octets originaux, y compris CR. Pour copier un fichier, employer par exemple cp /pro/HELLO /tmp/hello. Les lecteurs qui dépendent directement d'inodes V7 locaux, notamment du, ne sont pas tous compatibles.

Le programme de montage construit un index temporaire dans 84 blocs réservés de hd1. Il faut donc que le disque système soit inscriptible. Les contenus des fichiers restent sur hd2. Les données seedling, sapling, tree et la fourche de données des fichiers étendus sont prises en charge. La fourche de ressources, les dates, les types Apple et les permissions ProDOS ne sont pas exposés. Les noms de 15 caractères reçoivent un alias de 11 caractères suivi de ~ et de deux chiffres hexadécimaux. Le montage refuse les entrées incompatibles ou un index trop grand. La limite est de 255 objets, racine comprise, avec 52 blocs partagés entre répertoires, indirections et bloc creux. Les blocs de données physiques doivent être inférieurs à 64 457. Ne pas changer le support pendant le montage.

NFS reste limité aux formes simples de ls et cat sur /net avec le W5100.

## Uthernet I et FreeBSD

Voir [RESEAU-0.11.6.md](freebsd/RESEAU-0.11.6.md) pour le correctif de MAME, la configuration de tap65 et les tests. Le module W5100 reste prioritaire. En son absence, seule une détection positive du CS8900A permet de charger la pile logicielle depuis /bin/ping. L'exécution est limitée au premier plan sur un réseau local IPv4 /24.

    probe
    ifconfig 192.168.65.2
    ping 192.168.65.1
    udp 192.168.65.1 9000 bonjour
    tcp 192.168.65.1 9001 bonjour
    netstat

Les deux dernières commandes réseau nécessitent un serveur d'écho. Le paquet fournit freebsd/echo65.py. TCP gère une requête courte et un premier segment de réponse. Les autres protocoles de la version W5100 ne sont pas portés sur CS8900A.

## Réseau Uthernet II

Les commandes réseau ci-dessous sont des exécutables externes de /bin. Cette section décrit les fonctionnalités de la carte W5100 uniquement. La commande probe relance la détection. Les images réseau doivent provenir de la même construction que le noyau.

Utiliser des adresses IPv4 numériques sauf avec nslookup. Les services de démonstration sont en clair et limités à une session. Les réserver à un réseau de test isolé.

| Appel | Comportement |
|---|---|
| `ifconfig [ip masque passerelle]` | Affiche ou définit ensemble les trois adresses IPv4. |
| `dhcp` | Demande une configuration au serveur DHCP. |
| `dns [ip]`, `nslookup nom` | Affiche ou règle le résolveur, puis recherche une adresse A. |
| `tcp ip port texte`, `udp ip port texte` | Envoie une requête et attend une réponse. Port de 1 à 65535. |
| `listen port texte` | Accepte une connexion TCP de test et répond avec le texte. |
| `telnet ip [port]`, `telnetd [port]` | Client ou serveur sur le port 23 par défaut. Ctrl-] sort du client. Serveur à commandes limitées dont uname, pwd et quit. |
| `ftp ip get nom`, `ftp ip put nom` | Transfert anonyme en mode binaire passif EPSV sur le port 21, même nom local et distant. get exige une destination libre. |
| `ftpd [port]` | Serveur anonyme de lecture sous /pub, port 21 par défaut. Liste et récupération de fichiers. |
| `nfs ip port_mountd /export`, `nfs umount` | Monte un export en lecture seule sous /net ou le détache. Exemple avec nfs 192.0.2.1 20048 /export. Accès limité par ls /net et cat /net/nom. |

## Périmètre et vérification

Ce guide couvre les commandes installées dans /bin, le lien less et les commandes résidentes. Les neuf programmes de démonstration se trouvent dans /usr/bin. Les sources de référence se trouvent sous contrib/v7 et contrib/v7-sh. Le code effectivement construit pour la cible est réparti entre shell.c, extras.inc, msg.inc, bin-src, bash et x80. La présence d'un original d'archive dans contrib ne garantit pas sa compilation intégrale.

Depuis le répertoire des sources, après installation des dépendances et construction, exécuter `node test.cjs --toolchain` puis `python3 check-tools.py out/tools1.po`. Le second contrôle lit les octets des archives indépendamment des commandes de l'Apple II. Les journaux du kit sont produits par Apple2js avec le pont Lua. La machine réelle et MAME doivent être vérifiés séparément.

## Copie et inspection de fichiers

Les originaux UNIX V7 de dd, od et file sont dans contrib/v7. Leurs adaptations 65C02 sont dans x80. Les quatre commandes sont des exécutables externes de premier plan. hd réutilise od pour afficher les octets et les caractères côte à côte.

| Commande | Fonction |
|---|---|
| `dd if=source of=cible [options]` | Copie des enregistrements. Sans if, utiliser un tube. Sans of, sortie du shell. Les compteurs vont à la console. |
| `od [-odxhcb] [fichier] [+offset]` | Mots 16 bits little-endian en octal par défaut, décimal avec d, hexadécimal avec x ou h. c affiche les caractères et b les octets octaux. Options cumulables. |
| `hd [fichier] [+offset]` | Adresse hexadécimale, 16 octets par ligne et colonne ASCII. Comme od, remplace les lignes complètes identiques par une étoile. |
| `file chemin ...` ou `file -f liste` | Examine les premiers 512 octets. Reconnaît notamment les exécutables BSD65 0407, les archives, répertoires, périphériques et textes. Liste avec un chemin par ligne de 127 caractères au plus. |

Pour od et hd, le déplacement est exprimé en octal par défaut, en décimal avec un point final ou en hexadécimal avec le préfixe 0x. Le suffixe b multiplie par 512 en octal ou décimal. Sans fichier, fournir un tube.

### Options de dd

- `ibs=N` et `obs=N` règlent les tailles d'entrée et de sortie de 1 à 2048 octets, 512 par défaut. `bs=N` impose les deux tailles. `cbs=N` fixe la longueur des enregistrements de conversion jusqu'à 2048.
- `skip=N` saute N blocs d'entrée. `seek=N` positionne la sortie à N blocs et préserve le reste du fichier si N est positif. `count=N` limite le nombre de blocs lus. La valeur zéro signifie jusqu'à la fin comme en V7. Une seule entrée, `files=1`.
- Les suffixes w, b et k multiplient par 2, 512 et 1024. Le séparateur x permet les produits.
- `conv=liste` accepte ascii, ebcdic, ibm, lcase, ucase, swab, sync, noerror et notrunc séparés par des virgules. sync complète les blocs courts par des zéros. noerror poursuit après erreur de lecture. notrunc conserve la fin du fichier de destination.
- Par défaut, un fichier ordinaire de sortie existant est tronqué. La copie sur le même inode est refusée. Les accès directs de /dev/hd1 à /dev/hd9 sont réservés à la lecture. Le montage de hd2 nécessite un volume ProDOS valide. Pour préserver les octets binaires, utiliser of= directement.

Exemples pour examiner un exécutable et le bloc de volume ProDOS

    file /bin/ls /bin/wc /dev/hd2
    dd if=/bin/ls of=/tmp/header bs=16 count=1
    hd /tmp/header
    od -x /tmp/header
    dd if=/dev/hd2 of=/tmp/volume bs=512 skip=2 count=1
    hd /tmp/volume
