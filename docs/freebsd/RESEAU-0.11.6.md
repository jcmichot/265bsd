# BSD65 0.11.6 · Uthernet sous MAME 0.289 et FreeBSD 14.5

## Pourquoi la liste des pilotes est trompeuse

Le port FreeBSD 0.289 active USE_TAPTUN=1. Dans le code amont, la fonction
taptun_module::init annonce TUN/TAP Device sur les systèmes non Windows.
Le constructeur netdev_tap ouvre le périphérique sous Linux ou Windows.
La branche par défaut, utilisée sur FreeBSD, fixe m_fd à -1. Les méthodes
send et recv_dev retournent alors zéro. Un binaire modifié localement peut
avoir un comportement différent.

Le correctif fourni ouvre /dev/tap65 en lecture et écriture non bloquantes.
Le lien proposé est privé, sans pont avec le LAN, sans NAT, routage ou DHCP.
Choisir un autre réseau /24 aux deux extrémités si 192.168.65.0/24 est déjà
utilisé. Adapter aussi les deux adresses du serveur d'écho dans ce cas.

## Vérification préalable

Dans le répertoire du kit, vérifier que le slot 5 propose bien uthernet.

    mame -version
    mame -listnetwork
    mame apple2ee -listslots | grep -i uthernet
    mame apple2ee -sl5 uthernet -listdevices | grep -i -E 'uthernet|8900'
    netstat -rn -f inet

Si le binaire installé possède déjà un accès TAP opérationnel, conserver ce
binaire et adapter le numéro de périphérique à son pilote. Vérifier
l'ouverture avec fstat après avoir sélectionné l'interface dans MAME.

## Compiler un second exécutable sans remplacer le paquet

Ces commandes utilisent sh et un arbre de ports FreeBSD à la version 0.289
avec un répertoire de travail neuf. Si un autre build existe, le conserver
et choisir un WRKDIRPREFIX distinct pour toutes les commandes make. Prévoir
la place et les dépendances nécessaires pour reconstruire MAME.

    cd /home/vm/a2/mame0116
    kit=$PWD
    cd /usr/ports/emulators/mame
    make -V DISTVERSION
    make patch
    src=$(make -V WRKSRC)
    grep -n -E 'm_fd = -1|__linux__|__FreeBSD__' "$src/src/osd/modules/netdev/taptun.cpp"
    patch -d "$src" -p1 < "$kit/freebsd/mame-0.289-tap65.patch"
    make build
    install -m 755 "$src/mame" /usr/local/bin/mame-tap65

Arrêter la procédure en cas de version différente, d'échec de patch ou de
compilation. Aucun remplacement du paquet MAME habituel n'est nécessaire.
Le patch a été appliqué à la source amont 0.289 sur le banc. La compilation
de MAME sous FreeBSD et les échanges via un véritable TAP restent à vérifier.

## Créer le lien sur FreeBSD

En root, une fois par démarrage, pour le compte qui lancera MAME.

    cd /home/vm/a2/mame0116
    sh freebsd/tap65.sh jcmichot

Le script crée tap65 avec 192.168.65.1/24 et donne au compte indiqué
l'accès exclusif au nœud /dev/tap65 (mode 0600). Il refuse de modifier une
interface existante. Si ifconfig ne reconnaît pas le pilote, vérifier le
module if_tuntap du noyau FreeBSD. Si l'ouverture échoue, vérifier les droits
avec ls -l /dev/tap65 et la politique locale avec sysctl net.link.tap.user_open.
Le script ne change pas cette politique globale. Vérifier également les
règles locales de filtrage sur tap65, sans désactiver le pare-feu.

## Lancer MAME

Comme utilisateur normal, depuis le kit accessible en écriture à ce compte.

    cd /home/vm/a2/mame0116
    MAME=/usr/local/bin/mame-tap65 sh run.sh

Le script conserve la fenêtre 960×720, RAMWorks, TransWarp, TimeMaster,
le slot 6 vide et BOOTi. Le slot 5 reçoit uthernet. Pour retrouver le profil
précédent, utiliser UTHERNET=0 sh run.sh.

Ouvrir le menu de MAME avec Tab (activer l'interface partielle avec
Scroll Lock si le clavier est capturé). Dans Network Devices, sélectionner
TUN/TAP Device pour le CS8900A. Quitter proprement et relancer si nécessaire.
Le mode verbose doit annoncer « tap: /dev/tap65 open ». Ne pas confondre
l'affichage du nom de la carte dans BSD65 avec l'ouverture de l'interface.

Dans un autre terminal FreeBSD, contrôler l'interface, le descripteur et le trafic.

    ifconfig tap65
    fstat /dev/tap65
    tcpdump -eni tap65 'arp or icmp or udp port 9000 or tcp port 9001'

Si tap65 est DOWN après réouverture, exécuter ifconfig tap65 up en root.
Le numéro d'interface de MAME n'est pas le numéro 65 de FreeBSD.

## Tester depuis l'Apple II émulé

    probe
    ifconfig 192.168.65.2
    ping 192.168.65.1
    netstat

La réponse attendue est ICMP echo reply. Depuis FreeBSD, lancer le serveur
d'écho au premier plan sous le compte normal, sans privilège.

    python3 freebsd/echo65.py

Depuis BSD65, les deux commandes suivantes doivent renvoyer le texte envoyé.

    udp 192.168.65.1 9000 bonjour
    tcp 192.168.65.1 9001 bonjour

Le serveur ne répond qu'à 192.168.65.2. L'arrêter avec Ctrl-C. Après avoir
fermé MAME, le lien créé pour ce test peut être supprimé en root.

    ifconfig tap65 destroy

## Limites de la pile CS8900A

Le W5100 a priorité. Si seul un CS8900A est détecté, le chargeur lit
l'image de la pile logicielle depuis /bin/ping au lancement de ifconfig,
ping, udp et tcp. Le nom de la commande initiale sélectionne le service.
L'adresse IP et les compteurs persistent en RAM. La pile quitte la mémoire
au retour au shell. Il faut relancer ifconfig après redémarrage.

La pile gère ARP, IPv4 local /24 sans fragmentation, ICMP Echo client,
un datagramme UDP et un client TCP pour une requête et un premier segment
de réponse. Pas de passerelle, de résolution DNS, de DHCP, de service en
arrière-plan, de réassemblage, de flux TCP continu ni de gestion complète
des pertes. La retransmission est limitée au SYN. Le ping est à lancer
depuis BSD65. Aucun démon ne répond en permanence depuis l'Apple II.
Les services FTP, Telnet et NFS restent associés au W5100.

## Sources de vérification

- [Backend réseau de MAME 0.289](https://github.com/mamedev/mame/blob/mame0289/src/osd/modules/netdev/taptun.cpp)
- [Carte Uthernet Apple II](https://github.com/mamedev/mame/blob/mame0289/src/devices/bus/a2bus/uthernet.cpp)
- [Slots Apple II](https://github.com/mamedev/mame/blob/mame0289/src/devices/bus/a2bus/cards.cpp)
- [Émulation du CS8900A](https://github.com/mamedev/mame/blob/mame0289/src/devices/machine/cs8900a.cpp)
- [Port FreeBSD de MAME](https://github.com/freebsd/freebsd-ports/blob/main/emulators/mame/Makefile)
- [Manuel tap(4) de FreeBSD 14.5](https://github.com/freebsd/freebsd-src/blob/releng/14.5/share/man/man4/tap.4)
