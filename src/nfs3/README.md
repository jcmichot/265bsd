# NFSv3 sur 2.65BSD 0.27.39

Le client et le module de montage s’appuient tous deux sur `backend.inc`.
Le client historique conserve `/net` pour `ls`, `cat` et `nfs get`.
L’interface de montage passe par `remoteStart`, `remoteList` et
`remoteReadRange`. Chaque lecture partielle doit obtenir exactement le nombre
d’octets demandé. Une fin de fichier anticipée invalide la lecture.

La commande réserve le socket 0 du W5100 déjà configuré, sans réinitialiser
la puce. Le port UDP source est 900, mountd utilise le port fourni ou 20048 avec la syntaxe IP:/export et NFS
utilise 2049. AUTH_SYS envoie les identifiants 65534/65534. Ce protocole ne
garantit ni l’identité du serveur ni l’intégrité des données. Utiliser un réseau
de test isolé et un export en lecture seule.

## Implantation

- Un bloc de 1 024 octets correspond à deux secteurs V7. Sur un fichier de
  16 Kio, la lecture alignée s’est avérée plus rapide que celle de 1 280 octets.
- Le tampon de transmission à $B600 conserve la requête READ entre les appels.
  XID, offset et longueur sont les seuls champs variables.
- Le pilote lit l’en-tête UDP et le paquet RPC en une passe dans $B000..$B5FF.
  Le consommateur reçoit directement les données utiles. Il doit les utiliser
  avant la prochaine transaction, sans rappeler le module de lecture.
- Le transfert assembleur utilise des boucles séparées pour la lecture et
  l’écriture, avec retour explicite au début des anneaux de 2 Kio.
- Le client énumère les noms par READDIR et utilise LOOKUP puis GETATTR
  si les attributs sont absents. Seuls répertoires et fichiers réguliers sont
  retenus par le montage. Il ne résout pas les liens symboliques.
- Les limites du transport sont une requête synchrone en vol, 1 536 octets
  par réponse avec en-tête W5100 et 512 octets pour LOOKUP/GETATTR. En cas de
  perte, de dépassement ou de réponse inattendue, le client signale un échec.
  Les offsets de fichier sont sur 32 bits. Le chemin de l’export ne doit pas
  dépasser 255 octets.

## Construction et vérification

Depuis la racine de l’archive, lancer `sh rebuild.sh`. Le script récupère
la bibliothèque NETLIB et les symboles de la même compilation du noyau.
La commande nfs, le montage et le lecteur utilisent le même code RPC.

Sur un compte ordinaire avec les dépendances décrites dans
[le banc réseau](../tests/release39/network/README.md), exécuter les essais suivants.

    BANKS=1 python3 tests/release39/nfs.py "$DEPS" 265bsd-02739.po
    BANKS=31 python3 tests/release39/nfs.py "$DEPS" 265bsd-02739.po
    sh banc/run-all.sh compat

Le test autonome vérifie un appel READ par Kio pour 32, 150 et 256 Kio.
Il compte les cycles à 1 023 000 cycles/s et inclut les attentes du pont UDP
asynchrone. Les comparaisons entre protocoles du banc synchrone utilisent
1 000 000 cycles/s. Le message NFS ERROR en fin du test autonome confirme
le refus d’écraser une destination existante.
