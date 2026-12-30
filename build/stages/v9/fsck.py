#!/usr/bin/env python3
"""Contrôle V7 hors ligne. Correction facultative des compteurs sur une copie."""
from collections import Counter
from pathlib import Path
from struct import unpack_from
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))

def check(file, destination=None, recover=False, reservations=False):
    image = Path(file).read_bytes()
    def short(p):
        return unpack_from("<H", image, p)[0]
    def long_v7(p):
        return (short(p) << 16) | short(p+2)
    def require(ok, message):
        if not ok:
            raise ValueError(f"{file}: {message}")
    end = long_v7(514)
    first=short(512)
    capacity=(first-2)*8
    require(image[992:996]==b"B06!" and first in (66,1026) and (end+8063+276+14)*512==len(image), "géométrie")
    assigned = {}
    # Do not let stale references after EOF alias a returned block.
    unused_slots=[]

    def claim(b, owner):
        require(first<=b<end and b not in assigned, f"bloc {b}, propriétaire {owner}")
        assigned[b]=owner

    # Les blocs libres sont chaînés par groupes de 50.
    chain = 518
    while True:
        count = short(chain)
        require(1<=count<=50, "longueur de liste libre")
        group = [long_v7(chain+2+4*i) for i in range(count)]
        for b in group[1:]:
            claim(b, "libre")
        if not group[0]:
            break
        claim(group[0], "libre")
        chain = group[0]*512
    free = len(assigned)
    if destination is None:
        require(free==long_v7(512+418), "compteur de blocs libres")
    links, refs = {}, Counter()
    # Do not let dot links hide detached directory trees.
    children, parents, dotdot = {}, Counter(), {}
    for ino in range(1,capacity+1):
        node=1024+64*(ino-1)
        mode=short(node)
        if not mode:
            continue
        links[ino]=short(node+2)
        size=long_v7(node+8)
        require(size<=65090*512, f"taille inode {ino}")
        n=(size+511)//512
        def direct(i):
            p=node+12+3*i
            return image[p]*65536+short(p+1)
        blocks=[direct(i) for i in range(min(n,10))]
        def index_tree(b, depth, count):
            claim(b,ino)
            span=128**(depth-1)
            if reservations:
                unused_slots.extend((b*512+4*i,4) for i in range((count+span-1)//span,128))
            for i in range(0,count,span):
                child=long_v7(b*512+4*(i//span))
                if depth==1:
                    blocks.append(child)
                else:
                    index_tree(child,depth-1,min(span,count-i))
        for d,base in enumerate((10,138,16522),1):
            if n>base:
                index_tree(direct(9+d),d,min(128**d,n-base))
        if reservations and (mode&0o170000) in (0o100000,0o040000):
            for i in range(min(n,10),10):
                unused_slots.append((node+12+i*3,3))
            for i,base in enumerate((10,138,16522),10):
                if n<=base:unused_slots.append((node+12+i*3,3))
        for b in blocks:
            claim(b,ino)
        if mode&0o170000==0o040000:
            children[ino]=[]
            names=set()
            require(size%16==0,"taille répertoire")
            for offset in range(0,size,16):
                ptr=blocks[offset//512]*512+offset%512
                target=short(ptr)
                if not target:
                    continue
                name=image[ptr+2:ptr+16].split(b'\0')[0]
                require(name and name not in names and b'/' not in name, "entrée invalide")
                names.add(name)
                refs[target]+=1
                if name==b'.':
                    require(target==ino,"lien . incorrect")
                elif name==b'..':
                    dotdot[ino]=(ptr,target)
                else:
                    children[ino].append(target)
                    parents[target]+=1
            require({b'.',b'..'}<=names,"entrées de répertoire absentes")
    unused=capacity-len(links)
    if destination is None:
        require(short(512+422)==unused,"compteur inodes")
    del links[1]  # inode réservé aux blocs défectueux
    require(2 in children and dotdot[2][1]==2, "racine incorrecte")
    require(set(refs)<=set(links), "référence à un inode libre")
    require(reservations or len(assigned)==end-first,"blocs perdus")
    roots=sorted(i for i in links if i!=2 and not parents[i])
    for directory,entries in children.items():
        for i in entries:
            if i in children:
                require(i!=2 and parents[i]==1 and dotdot[i][1]==directory,
                        "parents de répertoire ambigus")
    pending=[2]+roots
    visited=set()
    while pending:
        i=pending.pop()
        if i not in visited:
            visited.add(i)
            pending.extend(children.get(i,()))
    require(visited==set(links),"cycle de répertoires isolé")
    if recover:
        from installbin import Volume
        from tempfile import TemporaryDirectory
        require(first==1026 and destination is not None, "volume 0.11 attendu")
        copy=bytearray(image)
        v=Volume(copy)
        require(free==long_v7(930) and short(934)==unused,"compteurs incorrects")
        # Work entirely in memory. Publish only after a full second audit.
        lost=v.directory(2,'lost+found')
        changed={lost,2}
        if lost not in links:
            refs[2]+=1
            refs[lost]=2
        for ino in roots:
            require(ino!=lost,"répertoire de récupération détaché")
            name='#'+str(ino)
            v.add(lost,name,ino)
            refs[ino]+=1
            changed.add(ino)
            if ino in children:
                ptr,old=dotdot[ino]
                require(old in children,"ancien parent illisible")
                v.put(ptr,lost)
                refs[old]-=1
                refs[lost]+=1
                changed.add(old)
            print("rattachement /lost+found/"+name)
        for i in changed:
            v.put(v.node(i)+2,refs[i])
        with TemporaryDirectory() as folder:
            temp=Path(folder)/"recovered.po"
            temp.write_bytes(copy)
            check(temp)
        with open(destination,"xb") as output:
            output.write(copy)
        return
    require(not roots and dict(refs)==links,"liens ou inodes orphelins")
    require(reservations or len(assigned)==end-first,"blocs perdus")
    if reservations:
        from installbin import Volume
        from tempfile import TemporaryDirectory
        require(destination is not None and first==1026, "image 0.27.39 requise")
        require(free==long_v7(930) and unused==short(934),"compteurs incohérents")
        lost=sorted(set(range(first,end))-assigned.keys())
        require(0<len(lost)<=12 and min(lost)>=1078,"réservation absente ou ambiguë")
        copy=bytearray(image)
        # Truncate only the uncommitted suffix. Never modify data below EOF.
        for address,width in unused_slots:
            b=long_v7(address) if width==4 else image[address]*65536+short(address+1)
            if b in lost:
                copy[address:address+width]=bytes(width)
        vol=Volume(copy)
        for block in lost:
            vol.release(block)
        with TemporaryDirectory() as work:
            scratch=Path(work)/'candidate.po'
            scratch.write_bytes(copy)
            check(scratch)
        with open(destination,'xb') as f:
            f.write(copy)
        print("Recovered",len(lost),"blocks",lost)
        return
    if destination is not None:
        # Les références et les listes ont été entièrement contrôlées.
        from struct import pack_into
        copy=bytearray(image)
        pack_into("<HHH",copy,930,0,free,unused)
        with open(destination,"xb") as output:
            output.write(copy)
        return check(destination)
    print(f"{file} OK, {len(links)} inodes nommés, {free} blocs libres")

if __name__=="__main__":
    if sys.argv[1:2]==["--reservations"]:
        if len(sys.argv)!=4:sys.exit("fsck.py --reservations source.po copie.po")
        check(sys.argv[2],sys.argv[3],reservations=True)
    elif sys.argv[1:2]==["--recover"]:
        if len(sys.argv)!=4:
            sys.exit("fsck.py --recover source.po copie.po")
        check(sys.argv[2],sys.argv[3],recover=True)
    elif sys.argv[1:2]==["--repair-counts"]:
        if len(sys.argv)!=4:
            sys.exit("fsck.py --repair-counts source.po copie.po")
        check(sys.argv[2],sys.argv[3])
    else:
        for name in sys.argv[1:] or ["out/bsd65.po"]:
            check(name)
