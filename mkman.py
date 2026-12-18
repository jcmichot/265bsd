"""Construit les pages texte ASCII pour la ROM 80 colonnes."""
from pathlib import Path
import html, re, textwrap, unicodedata
from collections import defaultdict
from aout import DEMOS
doc=Path("manual.md").read_text()
pages=defaultdict(list)
commands=({p.name for p in Path("out/bin").iterdir()}-{"prodos"})|set(DEMOS)|{"man","less"}
for line in (doc.split("### Diagnostics")[0]+doc[doc.index("## Fichiers et parcours"):]).splitlines():
    if not line.startswith("| `"): continue
    call,desc=line.strip("|").split("|",1)
    names=set()
    for example in re.findall(r"`([^`]+)`",call):
        name=example.split()[0].split("/")[-1]
        if re.fullmatch("[a-z][a-z0-9]{0,11}",name): names.add(name)
    for name in names:
        pages[name].append(call.strip()+"\n"+desc.strip())
def section(start,end):
    return doc.split(start,1)[1].split(end,1)[0].strip()
pages["vi"].append("Dans vi,"+section("Dans **vi**,","Dans **ed**"))
pages["ed"].append("Dans ed,"+section("Dans **ed**,","## Tâches"))
pages["sh"].append(section("### Tubes de processus en 0.11.6","### Diagnostics"))
pages["od"].append("Pour od et hd,"+section("Pour od et hd,","### Options de dd"))
pages["hd"].append(pages["od"][-1])
pages["find"].append(section("### find","## Texte"))
pages["dd"].append(section("### Options de dd","Exemples pour"))
pages["make"].append(section("### Syntaxe de make","### Sous-ensemble"))
pages["c4"].append(section("### Sous-ensemble de C","## Bourne"))
for shell in ("sh","bash"):
    pages.setdefault(shell,[]).append("TAB complete la commande ou le chemin. Ctrl-O et Ctrl-K coupent le suffixe. Sur Apple II, Ctrl-K en fin de ligne equivaut a Haut. Ctrl-P/N rappelle toujours les commandes.")
pages["man"]=["man [1] commande\nman /bin/ls\nman ou man -k\nAffiche le manuel ou son index. Espace avance d'une page, Entree d'une ligne, q quitte. Les pages sont dans /usr/man/man1."]
pages["mount"].append("""Disk II (ProDOS 140 Kio, 16 secteurs, lecture seule)
ls -la /dev
mkdir /prodos
mount -t prodos /dev/fds6d2 /prodos
df -h
umount /prodos
fds6d2 designe le lecteur 2 du slot 6. Deux noms par controleur detecte, meme sans disquette. Pour SmartPort, utiliser /dev/hd2.
16 volumes secondaires V7 ou ProDOS. V7 rw avec -o rw sur support inscriptible (1016 inodes maximum). Quitter son repertoire et le demonter avant de changer de support.""")
pages["umount"].append("Exemple : cd / puis umount /prodos. Voir man mount.")
pages["prodos"]=["Voir man mount. Exemple : mount -t prodos /dev/fds6d2 /pro"]
pages["df"]=["df [-h] [-i] ou df -hi\nSans option, blocs de 512 octets. -h affiche des tailles binaires. -i affiche les inodes V7. Le tiret indique une valeur indisponible sur ProDOS.\nExemples : df -h, df -i, df -hi. Voir man mount."]
pages["dmesg"]=["dmesg\nAffiche /var/log/messages. ***BOOT*** repere chaque demarrage avec la date UTC et la version du noyau si une horloge est disponible.\ndmesg | more"]
pages['ping']=["ping adresse_IP\nTeste la connectivite ICMP du pilote CS8900A. Exemple : ping 192.168.65.1"]
pages["pccx"]=["Passe interne PCC pour etiquettes et tableaux locaux. Voir man pcc."]
pages["pccw"]=["Passe interne PCC pour les calculs sur 32 et 64 bits. Lancer pcc, voir man pcc."]
pages["pcc16"]=["Passe interne PCC. Indices 16 bits, pages de 512 octets sur RAMWorks puis V7."]
pages["pccg16"]=["Generateur 65C02 sur arbres pagines 16 bits. Appel interne par pcc."]
pages["pccpack"]=["Passe interne PCC. Prepare les fenetres du generateur 65C02. Voir man pcc."]
pages["fstab"]=["/etc/fstab : device directory type options dump pass",
    "Exemple : /dev/hd2 /pro prodos ro 0 0",
    "16 volumes secondaires maximum. Types prodos (ro ou rw), v7 (ro ou rw). noauto desactive le rappel. Le repertoire doit exister. Sans entree, mount -a reprend /etc/mtab, ecrit apres montage et efface par umount.",
    "tmpfs /tmp tmpfs rw,size=auto 0 0. Remplacer auto par 8k ou 256k pour plafonner la memoire commune au demarrage."]
pages["tmpfs"]=["/tmp et /ram partagent des pages de 512 octets. /tmp deborde sur V7. /ram refuse une page si le pool est plein. Les inodes et la reservation des blocs utilisent V7. Les fichiers sont effaces au prochain demarrage. df -h indique les pages occupees. Voir man fstab."]
pages["ramfs"]=pages["tmpfs"]
pages["mount"].append("16 volumes secondaires maximum. Un repertoire V7 distinct par volume. Inodes secondaires 1 a 1023. Voir man fstab et man tmpfs.")
assert not commands-pages.keys(),commands-pages.keys()
pages['index']=["man commande  |  Espace : suite  |  q : quitter","\n".join(
    "".join(f"{n:<12}" for n in sorted(pages)[i:i+6]).rstrip()
    for i in range(0,len(pages),6))]
dest=Path("rootfs/usr/man/man1")
dest.mkdir(parents=True,exist_ok=True)
for topic,items in pages.items():
    lines=[topic.upper()+"(1)    BSD65 0.17.4-alpa",""]
    for entry in items:
        entry=html.unescape(entry).replace("**","").replace("`","").replace("’","'").replace("œ","oe").replace("—","-").replace("…","...")
        for line in unicodedata.normalize("NFKD",entry).encode("ascii","ignore").decode().splitlines():
            lines.extend(textwrap.wrap(line,76,break_on_hyphens=False) or [""])
        lines.append("")
    (dest/(topic+".1")).write_text("\n".join(lines))
print(len(pages),"manual pages")
