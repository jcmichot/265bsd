"""Installateur de la distribution. Le volume est traité sur une copie."""
from struct import unpack_from, pack_into
from hashlib import sha256
from pathlib import Path


class Volume:
    def __init__(self, data):
        self.data = data

    def word(self, p):
        return unpack_from('<H', self.data, p)[0]

    def put(self, p, n):
        pack_into('<H', self.data, p, n)

    def alloc(self):
        count = self.word(518)
        if not 1 <= count <= 50:
            raise ValueError("Liste libre invalide")
        b = self.word(522 + (count - 1) * 4)
        if not 1078 <= b < self.word(516):
            raise ValueError("Volume plein ou bloc invalide")
        if count == 1:
            self.data[518:720] = self.data[b*512:b*512+202]
        else:
            self.put(518,count-1)
        self.put(932,self.word(932)-1)
        self.data[b*512:b*512+512] = bytes(512)
        return b

    def release(self,b):
        if not 1078 <= b < self.word(516):
            raise ValueError('Bloc protégé')
        count = self.word(518)
        if count == 50:
            self.data[512*b:512*b+202] = self.data[518:720]
            count = 0
        pack_into('<HH',self.data,520+4*count,0,b)
        self.put(518,count+1)
        self.put(932,self.word(932)+1)

    @staticmethod
    def node(ino):
        return 1024+64*(ino-1)

    def size(self, ino):
        node = self.node(ino)
        return (self.word(node+8)<<16) | self.word(node+10)

    def blocks(self,ino):
        """Read V7 direct, single and double indirect addresses."""
        node = self.node(ino)
        count = (self.size(ino)+511)//512
        if count>16522:
            raise ValueError('Triple indirection is not supported by the installer')
        for index in range(count):
            if index < 10:
                yield self.word(node+13+3*index)
                continue
            if index < 138:
                table = self.word(node+43)
                slot = index-10
            else:
                group,slot=divmod(index-138,128)
                table=self.word(512*self.word(node+46)+4*group+2)
            yield self.word(512*table+4*slot+2)

    def bytes(self,ino):
        return b''.join(self.data[b*512:b*512+512] for b in self.blocks(ino))[:self.size(ino)]

    def entries(self,ino):
        content = self.bytes(ino)
        result = {}
        for pos in range(0,len(content),16):
            target,name = unpack_from('<H14s',content,pos)
            if target:
                result[name.split(b'\0')[0].decode('ascii')]=target
        return result

    def newnode(self,mode):
        for ino in range(19,8193):
            node=self.node(ino)
            if not self.word(node):
                self.data[node:node+64]=bytes(64)
                self.put(node,mode)
                self.put(node+2,1)
                self.put(934,self.word(934)-1)
                return ino
        raise ValueError('Inodes épuisés')

    def add(self,parent,name,target):
        node=self.node(parent)
        size=self.word(node+10)
        if not 1<=len(name)<=14 or '/' in name or name in self.entries(parent):
            raise ValueError('Nom en conflit '+name)
        if size>=5120:
            raise ValueError('Répertoire trop grand')
        if size%512==0:
            b=self.alloc()
            self.put(node+13+3*(size//512),b)
        else:
            b=list(self.blocks(parent))[-1]
        pack_into('<H14s',self.data,512*b+size%512,target,name.encode('ascii'))
        self.put(node+10,size+16)

    def directory(self,parent,name):
        current=self.entries(parent).get(name)
        if current:
            if self.word(self.node(current))&0xf000!=0x4000:
                raise ValueError(name+' existe et ne désigne pas un répertoire')
            return current
        ino=self.newnode(0o40755)
        self.add(parent,name,ino)
        self.add(ino,'.',ino)
        self.add(ino,'..',parent)
        for directory in (parent,ino):
            pos=self.node(directory)+2
            self.put(pos,self.word(pos)+1)
        return ino

    def file(self,parent,name,content,mode,known=None):
        if len(content)>16522*512:
            raise ValueError("File exceeds double indirect limit")
        target=self.entries(parent).get(name)
        if target:
            if content==self.bytes(target):
                return
            node=self.node(target)
            # Les bibliothèques cc65 diffèrent selon le profil de compilation.
            if isinstance(known,str):
                known=[known]
            if (not known or sha256(self.bytes(target)).hexdigest() not in known or
                    self.word(node+2)!=(2 if parent==10 and name=="more" and self.entries(parent).get("less")==target else 1) or target<19):
                raise ValueError('Fichier personnalisé conservé, migration annulée : '+name)
            for block in list(self.blocks(target)):
                self.release(block)
            if self.word(node+43):
                self.release(self.word(node+43))
            root=self.word(node+46)
            if root:
                for i in range((self.size(target)+511)//512-138,0,-128):
                    self.release(self.word(root*512+4*((i-1)//128)+2))
                self.release(root)
            self.data[node+8:node+64]=bytes(56)
        else:
            target=self.newnode(mode)
            self.add(parent,name,target)
            node=self.node(target)
        self.put(node+8,len(content)>>16)
        self.put(node,mode)
        self.put(node+10,len(content)&65535)
        for i in range(0,len(content),512):
            block=self.alloc()
            part=content[i:i+512]
            self.data[block*512:block*512+len(part)]=part
            index=i//512
            if index<10:
                self.put(node+13+3*index,block)
            else:
                if index==10:
                    indirect=self.alloc()
                    self.put(node+43,indirect)
                if index==138:
                    root=self.alloc()
                    self.put(node+46,root)
                if index>=138 and (index-138)%128==0:
                    indirect=self.alloc()
                    self.put(root*512+4*((index-138)//128)+2,indirect)
                self.put(indirect*512+4*((index-10)%128)+2,block)


def install(disk,programs,*,fixture=False,old=None):
    v=Volume(disk)
    pager=False
    for name,content in programs:
        if name=="less" and old is not None and not fixture:
            # Reconstruire le lien physique quand la source est une image.
            continue
        if name=="more" and not fixture:
            pager=True
        flags=0
        if not fixture:
            from struct import unpack_from
            magic,text,data,bss,syms,entry,reloc,flags=unpack_from('<8H',content)
            wide=entry==0x7000 and flags==4 and not (syms or reloc) and text>0
            if (magic!=0o407 or (entry!=0x8000 and not wide) or flags not in (0,1,3,4,12,16,36,68,1025,1028,2049,2053)
                or len(content)!=16+text+data+(syms<<16 if flags==1025 else syms)+reloc
                or text+data+bss>(20480 if wide else 16384 if flags&20 else 7680)):
                raise ValueError('a.out invalide '+name)
        v.file(10,name,content,0o101555 if flags&4 else 0o100555,(old or {}).get(name))

    if pager:
        entries=v.entries(10)
        target=entries["more"]
        if "less" in entries and entries["less"]!=target:
            raise ValueError("Conflit avec /bin/less")
        if "less" not in entries:
            v.add(10,"less",target)
            n=v.node(target)+2
            v.put(n,v.word(n)+1)


def system_dirs(v):
    v.directory(2,"lost+found")
    dev=v.directory(2,"dev")
    if set(v.entries(dev))!={".",".."}:
        raise ValueError("/dev non vide, conserver ses fichiers avant migration")
    v.put(v.node(dev),0o40555)
    log=v.directory(v.directory(2,"var"),"log")
    if "messages" not in v.entries(log):
        v.file(log,"messages",b"",0o100644)

def binaries(image):
    v=Volume(image)
    for name,i in v.entries(10).items():
        if i>=19:
            yield name,v.bytes(i)

def system_files(disk,files,old=None):
    v=Volume(disk)
    for folder,parent,mode in [('lib',2,0o100444),('include',13,0o100444)]:
        target=v.directory(parent,folder)
        for name,data in files(folder):
            v.file(target,name,data,0o101555 if name in ("c65","prodos","doswrite","pcopy","pccinit","shparse","b2lex","bash205") else mode,(old or {}).get(folder+"/"+name))

def manuals(disk, pages):
    """Les pages sont des fichiers texte V7 ordinaires, lisibles avec more."""
    v=Volume(disk)
    section=v.directory(v.directory(13,"man"),"man1")
    for name,data in pages:
        v.file(section,name,data,0o100444)
