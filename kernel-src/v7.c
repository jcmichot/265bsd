/* Cleared by startup with the other Language Card tables. */
#pragma bss-name ("TASKDATA")
/* V7 little-endian PDP-11. Blocs de 512, inode 64, dirent 16.
 * Adaptation de bmap et de la liste de blocs libres V7.
 * Copyright(C) Caldera International Inc. 2001-2002. All rights reserved.
 * Conditions et exclusion de garantie dans LICENSE-Caldera.txt.
 */
#include "sys.h"
#define WORD(a) (*(u16*)(a))
#define ROOT 2
#define LAST 8192
static u16 first=1078,last=8192;
u8 writing;
#define MODE(n) WORD(n)
#define SIZE(n) WORD((n)+10)
#define COUNT WORD(super+6)
#define FREE WORD(super+420)
#define IFREE WORD(super+422)
#define VALID(b) ((b)>=first && (b)<end)
#define TMP ((u8*)0x0a00)
/* Keep the V7 buffer in aligned main RAM so io() can read directly.
 * The superblock still lives in the Language Card. The first read
 * fills the whole buffer before use (cached starts at zero). */
u8 super[512];
#pragma bss-name(push,"V7CACHE")
static u8 cache[512];
#pragma bss-name(pop)
#pragma bss-name(push,"TASKDATA")
static u16 cached,end;
u16 end2;
#pragma bss-name(pop)
/* The boot disk driver runs before the Language Card is mapped. */
#pragma bss-name(push,"BSS")
u8 second; /* bit de sélection du second lecteur ProDOS */
u16 cwd=ROOT,swapStart;
#pragma bss-name(pop)
u16 fileMode=0x81a4;
char pathbuf[80]="/";

/* Cache direct en AUX, écritures synchrones et invalidation sur erreur.
 * 32 lignes sur la machine de base, 128 sur RAMWorks. */
#pragma bss-name(push,"SHELLSTATE")
u16 tags[128];
#pragma bss-name(pop)
u16 hits,misses;
u16 streamSize;
u8 fsStage,noCache;
u8 reserved;
/* Écarter les quatre lignes AUX empruntées par le shell enfant. */
void reserveShell(u8 on){reserved=on;memset(tags,0,8);}
static u8 slot(u16 b) {
    u8 index=b&(bankCount>=8?127:bankCount>=6?63:31);
    if(index>=24&&index<32)return index-8; /* historique AUX $5000..5fff */
    return reserved&&index<4?index+4:index;
}
static void copyline(u8 op,u8 index) {
    auxblock(op,index<32?0:bankmap[5+index/32-1],0x20+2*(index&31),cache);
}
static u8 readblk(u16 b) {
    if(!b) return 0;
    if(second) {
        cached=0;
        /* Les métadonnées ProDOS ont un index privé par montage.
         * Les données restent sur le volume original en lecture seule. */
        if(b>=end2)return 0;
        if(mountedPro){
            if(b<1078){
                u8 ok;
                second=0;
                ok=io(1,MBASE[MSLOT]+(b<1026?b-2:b-994),cache);
                second=128;
                return ok;
            }
            second=proDrive;
            b-=1078;
        }else {second=proDrive;if(writing)cached=b;}
        return io(1,b,cache);
    }
    if(cached==b) return 1;
    cached=0;
    if(b>=end) return 0;
    if(noCache) {
        if(!io(1,b,cache))return 0;
    } else if(tags[slot(b)]==b) {
        hits++;
        copyline(1,slot(b));
    } else {
        misses++;
        if(!io(1,b,cache)) return 0;
        copyline(2,slot(b));
        tags[slot(b)]=b;
    }
    cached=b;
    return 1;
}
static u8 syncblk(void) {
    u8 index=slot(cached);
    if(writing)return cached&&io(2,cached,cache);
    tags[index]=0;
    if(!cached || !io(2,cached,cache)) {cached=0;return 0;}
    /* Ne publier la ligne en AUX qu’après relecture et comparaison. */
    if(!noCache){copyline(2,index);tags[index]=cached;}
    return 1;
}
u16 poolSize,poolUsed;
static u8 syncsuper(void) { return io(2,1,super); }
#pragma code-name(push,"EARLY")
static u8 mount(void) {
    u8 page;
    poolSize=bankCount==64?2039:bankCount>8?((u16)(bankCount-7)<<5)-9:23;
    /* Discard the previous boot's mappings, including after a warm reset. */
    memset(MROOT,0,132);
    memset(cache,0,512);
    if(bankCount>8)for(page=0x10;page<0x1e;page+=2)
        auxblock(2,bankmap[8],page,cache);
    auxblock(2,0,0x80,cache); /* new extended allocation directory */
    cache[0]=1; /* boot cleanup pending */
    auxblock(2,0,0x60,cache);
    if(!io(1,1,super)||WORD(super)!=1026||WORD(super+2)||memcmp(super+480,"B06!",4)||COUNT>50) return 0;
    end=WORD(super+4);
    if(end<1094||end>65535u-SWAPBLOCKS-OVL_SIZE*OVL_COUNT-(1346+XBLOCKS)) return 0;
    swapStart=end+OVL_SIZE*OVL_COUNT+(1346+XBLOCKS);
    return readblk(2) && MODE(cache+64)==0x41ed;
}
#pragma code-name(pop)
static u16 allocblk(void) {
    u16 b;
    if(!COUNT||COUNT>50||!FREE) return 0;
    b=WORD(super+10+(COUNT-1)*4);
    if(!VALID(b)) return 0;
    if(COUNT==1) {
        if(!readblk(b)||WORD(cache)>50) return 0;
        memcpy(super+6,cache,202);
    } else --COUNT;
    --FREE;
    if(!syncsuper()) return 0;
    memset(cache,0,512); cached=b;
    return syncblk()?b:0;
}
static u8 release(u16 b) {
    if(!VALID(b)) return 0;
    if(COUNT>50)return 0;
    if(COUNT==50) {
        memset(cache,0,512);
        memcpy(cache,super+6,202);
        cached=b;
        if(!syncblk()) return 0;
        COUNT=0;
    }
    WORD(super+8+COUNT*4)=0;
    WORD(super+10+COUNT*4)=b;
    ++COUNT; ++FREE;
    return syncsuper();
}
u8 inode(u16 ino,u8 *node,u8 put) {
    u8 *ptr;
    if(!ino||ino>last||!readblk(2+(ino-1)/8)) return 0;
    ptr=cache+((ino-1)&7)*64;
    if(!put) { memcpy(node,ptr,64); return 1; }
    stamp(node);
    memcpy(ptr,node,64);
    return syncblk();
}
static u16 attr(u16 ino,u8 index) {
    if(!ino||ino>last||!readblk(2+(ino-1)/8)) return 0;
    return WORD(cache+((ino-1)&7)*64+index);
}
/* Entiers PDP-11 stockés mot fort en premier. */
static u32 length32(u8 *node) {
    return ((u32)WORD(node+8)<<16)|SIZE(node);
}
static u32 fsize(u16 ino) {
    return ((u32)attr(ino,8)<<16)|attr(ino,10);
}
#pragma code-name(push,"FD")
static u16 fmode(u16 ino) { return attr(ino,0); }
#pragma code-name(pop)

/* Une allocation déplace le tampon. Relire le parent avant sa mise à jour. */
static u16 indirect(u16 parentBlock,u16 index,u8 grow) {
    u16 off=2+4*index,b;
    if((second&&!writing?parentBlock<3:!VALID(parentBlock))||!readblk(parentBlock)) return 0;
    b=WORD(cache+off);
    if(!b && grow) {
        b=allocblk();
        if(!b || !readblk(parentBlock)) return 0;
        WORD(cache+off)=b;
        if(!syncblk()) return 0;
    }
    return b;
}
static u16 map(u8 *node,u16 index,u8 grow) {
    /* Treize adresses V7. Chaque bloc indirect contient 128 mots PDP-11. */
    u8 *p=node+13+3*(index<10?index:index<138?10:index<16522?11:12);
    u16 b=WORD(p);
    if(!b && grow){b=allocblk();WORD(p)=b;}
    if(index>=16522){
        index-=16522;
        b=indirect(b,index>>14,grow);
        if(!b)return 0;
        index=(index&16383)+138;
    }
    if(index>=138){
        index-=138;
        b=indirect(b,index>>7,grow);
        if(!b)return 0;
        b=indirect(b,index&127,grow);
    }else if(index>=10)b=indirect(b,index-10,grow);
    return b>=(second?3:1026) && b<(second?end2:end)?b:0;
}
/* Temporary file data. The spare inode byte at offset 51 marks the allocation policy,
 * inherited by descendants. Directories and indirect blocks remain on V7.
 * Block zero is unavailable. Use DMA only between calls to the disk driver.
 * The on-disk allocated block is zeroed and reserved until truncate. */
#define POOL ((u16*)0x7600)
#define STRICT 2
/* Hash by the reserved V7 block. Zero ends a search, 65535 is a
 * deleted entry. Only the V7 allocator can introduce a new key. */
static void directoryPage(u8 op,u8 group){
    if(group)auxblock(op,bankmap[8],14+2*group,POOL);
    else auxblock(op,0,0x60,POOL);
}
static u16 tempSlot(u16 block,u8 op) {
    u16 i,start,*key;
    u8 group=255;
    if(op==2&&poolUsed==poolSize)return 0;
    start=i=1+block%(bankCount==64?919:poolSize);
    do{
        if(group!=(i>>8)){
            group=i>>8;
            directoryPage(1,group);
        }
        key=POOL+(u8)i;
        if(op==2){
            if(!*key||*key==65535u){
                /* Keep the same hash modulus throughout a guest session.
                 * Do not turn a free slot into a pointer into guest RAM. */
                if(bankCount==64 && maxproc==35 && i>=920 && i<1816)return 0;
                *key=block;poolUsed++;
                directoryPage(2,group);
                return i;
            }
        }else{
            if(!*key)return 0;
            if(*key==block){
                if(op==3){
                    *key=65535u;poolUsed--;
                    directoryPage(2,group);
                }
                return i;
            }
        }
        if(++i>poolSize)i=1;
    }while(i!=start);
    return 0;
}
static void tempPage(u8 op,u16 i){
    /* 23 pages in AUX0, 32 per bank 8..63, then 16 per bank 16..29.
     * The last region is disjoint from the PCC spool in banks 5..15. */
    if(i>=16)i+=8; /* AUX0 $8000..$8fff holds terminal drivers, xmalloc metadata and saved shell variables. */
    if(i<32)auxblock(op,0,0x60+2*i,cache);
    else if(i<1824)auxblock(op,bankmap[7+(i>>5)],0x20+2*(i&31),cache);
    else auxblock(op,bankmap[16+((i-1824)>>4)],0xa0+2*(i&15),cache);
    cached=0;
}
/* Transfert par morceaux pour éviter de charger le fichier entier. */
static u16 transfer(u16 ino,u32 offset,void *data,u16 len,u8 put) {
    u8 node[64];
    u16 n,b,total=0;
    u16 slotNo;
    u32 size;
    if(!inode(ino,node,0)) return 0;
    size=length32(node);
    if(offset>size || size>33326080UL) return 0;
    if(put) {
        if(readOnly)return 0;
        if(len && offset+len>size && FREE<4 && (offset+len+511)/512>(size+511)/512)return 0;
        if(!(MODE(node)&0200)||len>33326080UL-offset) return 0;
    } else if(len>size-offset) len=size-offset;
    while(len) {
        n=512-(offset&511);
        if(n>len) n=len;
        /* Refuse before allocating an unreachable V7 block. */
        if(put&&node[51]==STRICT&&!(MODE(node)&DIR)&&offset>=size&&
           !(offset&511)&&poolUsed==poolSize)break;
        b=map(node,offset>>9,put);
        if(!b)break;
        slotNo=0;
        if(!second && node[51] && !(MODE(node)&DIR)){
            /* Only fresh blocks may enter RAM. A spilled block must
             * keep all its previous bytes after a partial overwrite. */
            slotNo=tempSlot(b,put&&offset>=size&&!(offset&511)?2:1);
            if(!slotNo&&node[51]==STRICT)break;
        }
        if(slotNo)tempPage(1,slotNo);
        /* MP1 retains the assembled page in RAMWorks. Stream interior
         * blocks only. Keep partial boundary blocks and all metadata in
         * the shared cache, including on the next sequential page. */
        else if(n==streamSize){
            cached=0;
            if(!io(1,b,cache))break;
        }else if(!readblk(b))break;
        if(put) {
            memcpy(cache+(offset&511),(u8*)data+total,n);
            if(slotNo)tempPage(2,slotNo);
            else if(!syncblk()) break;
        } else memcpy((u8*)data+total,cache+(offset&511),n);
        total+=n; len-=n; offset+=n;
    }
    if(put && total) {
        if(size<offset) { SIZE(node)=offset; WORD(node+8)=offset>>16; }
        if(!inode(ino,node,1)) return 0;
    }
    return total;
}
static u16 readfile(u16 i,u32 o,void *p,u16 n) {return transfer(i,o,p,n,0);}
static u16 writefile(u16 i,u32 o,void *p,u16 n) {return transfer(i,o,p,n,1);}
/* Les donnees ont deja ete liberees. Relire le parent apres chaque
 * fils car release peut remplacer le tampon bloc. Profondeur bornee a 3. */
static u8 freeTree(u16 b,u8 depth){
    u16 i;
    if(!b)return 1;
    if(depth>1)for(i=0;i<128;i++){
        if(!readblk(b)||!freeTree(WORD(cache+2+i*4),depth-1))return 0;
    }
    return release(b);
}
static u8 truncate(u16 ino) {
    u8 node[64],empty[64];
    u16 n,b;
    if(readOnly||!inode(ino,node,0)||!(MODE(node)&0200)) return 0;
    memcpy(empty,node,64); memset(empty+8,0,43);
    if(!inode(ino,empty,1)) return 0;
    n=length32(node)/512+((SIZE(node)&511)!=0);
    while(n) {
        b=map(node,--n,0);
        if(!second&&b&&node[51]&&!(MODE(node)&DIR))tempSlot(b,3);
        if(b&&!release(b)) return 0;
    }
    if(!freeTree(WORD(node+49),3)||!freeTree(WORD(node+46),2))return 0;
    b=WORD(node+43);
    return (!b||release(b))&&syncsuper();
}

/* Parcours du répertoire par bloc, sans hypothèse sur son emplacement. */
static u16 hole,match;
static u16 search(u16 dir,const char *name) {
    u8 node[64];
    u16 base,i,b;
    hole=BAD;
    if(!inode(dir,node,0)||!(MODE(node)&DIR)) return 0;
    for(base=0;base<SIZE(node);base+=512) {
        b=map(node,base>>9,0);
        if(!readblk(b)) { hole=BAD;return 0; }
        for(i=0;i<512 && i<SIZE(node)-base;i+=16) {
            if(!WORD(cache+i)) {
                if(hole==BAD) hole=base+i;
            } else if(!strncmp(name,(char*)cache+i+2,14)) {
                match=base+i;
                return WORD(cache+i);
            }
        }
        if(base>=65024u) break;
    }
    if(hole==BAD) hole=SIZE(node);
    return 0;
}
static u16 parent;
static char leaf[15];
/* Le point de montage est identifié par son inode V7, y compris si
 * le chemin contient un alias relatif. Le parent ne doit jamais être
 * réutilisé par create ou unlink après une traversée en lecture seule. */
#pragma bss-name(push,"TASKDATA")
u16 mountIno;
#pragma bss-name(pop)
extern u16 __fastcall__ fdLookup(char *);
extern u16 __fastcall__ decodeVolume(u16);
extern u16 __fastcall__ enterVolume(u16);
static u16 lookup(const char *p) {
    u16 here=*p=='/'?ROOT:cwd;
    u8 n;
    parent=0;
    here=decodeVolume(here);
    for(;;){
        while(*p=='/')p++;
        if(!here||!*p)break;
        n=0;
        while(*p&&*p!='/'){
            if(n==14){here=0;goto done;}
            leaf[n]=*p++;
            if(second&&mountedPro&&leaf[n]>='a'&&leaf[n]<='z')leaf[n]-=32;
            n++;
        }
        leaf[n]=0;
        if(second&&here==ROOT&&!strcmp(leaf,"..")){
            second=0;here=mountIno;
        }
        /* Intercept the last component only. V7 still resolves . and .. */
        if(!second && here==devDir && leaf[0]!='.'){
            here=0;
            if(*p)break;
            if(!strcmp(leaf,"null"))here=32769u;
            else if(!strcmp(leaf,"console"))here=32770u;
            
            else if(leaf[0]=='h'&&leaf[1]=='d'&&!leaf[3]){
                n=leaf[2]-'0';
                if(n && n<=9 && diskBlocks[n])here=32770u+n;
            }else here=fdLookup(leaf);
            break;
        }
        if(!*p){
            if(!second&&here!=devDir)parent=here;
            if(second&&MKIND[MSLOT]==3)parent=0x4000+((u16)MSLOT<<10)+here;
        }
        here=search(here,leaf);
        if(here&&!second){here=enterVolume(here);if(second)parent=0;}
    }
done:
    if(second&&here)here=CHILDINO(16384u+((u16)MSLOT<<10),here);
    second=0;
    return here;
}

static u8 changeLinks(u16 ino,int delta) {
    u8 n[64];
    if(!inode(ino,n,0)) return 0;
    WORD(n+2)+=delta;
    return inode(ino,n,1);
}
/* Only one operation owns the V7 buffers. Borrow the superblock for
 * a secondary transaction and invalidate the block cache on return. */
static u16 finishWrite(u16 result){
    if(writing){
        writing=second=0;
        cached=0;first=1078;last=LAST;
        end=swapStart-(OVL_SIZE*OVL_COUNT+(1346+XBLOCKS));
        if(!io(1,1,super)){readOnly=1;return 0;}
    }
    return result;
}
static u8 beginWrite(u16 handle){
    if(handle<=LAST)return 1;
    if(handle<16384||handle>=32768u||MKIND[MSERIAL(handle)]!=3)return 0;
    decodeVolume(handle);
    writing=1;second=proDrive;
    if(!readOnly&&io(1,1,super)&&WORD(super+4)==end2&&COUNT<=50){
        first=WORD(super);
        if(first>=3&&first<=129){
            last=(first-2)*8;
            end=end2;
            if(LOCALINO(handle)<=last)return 1;
        }
    }
    return finishWrite(0);
}
static u16 createLocal(u8 dir) {
    u16 ino,at;
    u8 node[64],ent[32];
    fsStage=1;

    fsStage=2;
    if(!IFREE||FREE<4)return 0;
    fsStage=3;
    if(!writing&&parent==ROOT&&!strcmp(leaf,"net")) return 0;
    at=hole;
    for(ino=3;ino<=last;ino++) {
        if(!inode(ino,node,0)) return 0;
        if(!MODE(node)) break;
    }
    if(ino>last) return 0;
    memset(node,0,64);
    if(!writing)node[51]=attr(parent,50)>>8;
    MODE(node)=dir==2?0010644:dir?0x41ed:fileMode;
    if(dir==2)dir=0;
    WORD(node+2)=dir?2:1;
    fsStage=4;
    if(!inode(ino,node,1)) return 0;
    --IFREE;
    fsStage=5;
    if(!syncsuper()) return 0;
    if(dir) {
        memset(ent,0,32);
        WORD(ent)=ino; ent[2]='.';
        WORD(ent+16)=parent; ent[18]=ent[19]='.';
        if(writefile(ino,0,ent,32)!=32||!changeLinks(parent,1)) return 0;
    }
    memset(ent,0,16); WORD(ent)=ino;
    memcpy(ent+2,leaf,strlen(leaf));
    fsStage=6;
    if(writefile(parent,at,ent,16)!=16)return 0;
    fsStage=0;
    return ino;
}
static u16 create(const char *name,u8 dir){
    u16 handle,ino;
    if(readOnly||lookup(name)||!parent||hole==BAD||!beginWrite(parent))return 0;
    handle=parent;
    parent=LOCALINO(parent);
    ino=finishWrite(createLocal(dir));
    return ino?CHILDINO(handle,ino):0;
}
static u8 removeLocal(u16 ino,u8 dir) {
    u16 at=match,i;
    u8 node[64],ent[16];
    if(ino<=2||(!writing&&(ino==12||ino==19||ino==devDir))||!strcmp(leaf,".")||!strcmp(leaf,"..")) return 0;
    if(!inode(ino,node,0)||!(MODE(node)&0200)||!!(MODE(node)&DIR)!=dir) return 0;
    if(!dir && WORD(node+2)>1) {
        memset(ent,0,16);
        return writefile(parent,at,ent,16)==16 && changeLinks(ino,-1);
    }
    if(dir) for(i=32;i<SIZE(node);i+=16) {
        if(readfile(ino,i,ent,16)!=16||WORD(ent)) return 0;
    }
    memset(node,0,64);
    if(writefile(parent,at,node,16)!=16||!truncate(ino)||!inode(ino,node,1)) return 0;
    if(dir&&!changeLinks(parent,-1)) return 0;
    ++IFREE;
    return syncsuper();
}

static u8 unlinkfile(const char *name,u8 dir){
    u16 ino=lookup(name);
    if(!ino||ino==cwd||!parent||!beginWrite(ino))return 0;
    parent=LOCALINO(parent);
    return finishWrite(removeLocal(LOCALINO(ino),dir));
}
u8 linkfile(char *src,char *dst) {
    u16 ino=fs->find(src);
    u8 ent[16];
    if(ino<=14||ino>=32768u||(fs->mode(ino)&DIR)||lookup(dst)||!parent||hole==BAD)return 0;
    /* Directory entries contain local inode numbers only. */
    if((ino>=16384||parent>=16384)&&((ino^parent)&0xfc00))return 0;
    if(parent==ROOT&&!strcmp(leaf,"net"))return 0;
    if(!beginWrite(ino))return 0;
    parent=LOCALINO(parent);ino=LOCALINO(ino);
    if((attr(ino,50)>>8)!=(attr(parent,50)>>8))return finishWrite(0);
    memset(ent,0,16);WORD(ent)=ino;memcpy(ent+2,leaf,strlen(leaf));
    return finishWrite(writefile(parent,hole,ent,16)==16 && changeLinks(ino,1));
}
#include "vfs.inc"
const Filesystem *fs=&v7;

u16 storefile(char *name,void *data,u16 length,u8 append) {
    u16 ino=fs->find(name);
    u32 offset;
    /* Ne pas tronquer un fichier si le volume ne peut pas contenir
     * la sauvegarde. Une marge couvre inode, répertoire et indirection. */
    fsStage=2;
    if(length && ino<=LAST && FREE<length/512+4)return 0;
    if(!ino) ino=fs->create(name,0);
    if(!ino||(fs->mode(ino)&(DIR|0010000))) return 0;

    fsStage=7;
    if(!append&&!fs->truncate(ino)) return 0;
    fsStage=8;
    offset=fs->size(ino);
    if(fs->write(ino,offset,data,length)!=length)return 0;
    fsStage=0;return ino;
}
u8 chdir65(const char *name) {
    u16 ino=fs->find(name);
    char path[80],*endp;
    const char *q;
    if(!ino||ino>=32768u||!(fs->mode(ino)&DIR)) return 0;
    strcpy(path,*name=='/'?"/":pathbuf);
    while(*name) {
        if(*name=='/') { name++; continue; }
        q=name;
        while(*name&&*name!='/') name++;
        if(name-q==1 && q[0]=='.') continue;
        if(name-q==2 && !strncmp(q,"..",2)) {
            endp=strrchr(path,'/');
            endp[endp==path]=0;
        } else {
            if(strlen(path)+1+(name-q)>=sizeof(path)) return 0;
            if(path[1]) strcat(path,"/");
            strncat(path,q,name-q);
        }
    }

    strcpy(pathbuf,path); cwd=ino;
    return 1;
}

/* Le compilateur appelle cette routine uniquement sur un nouveau fichier. */
u8 markexec(u16 ino) {
    Exec header;
    u8 node[64];
    if(ino<=14||!executable(ino,&header)||!beginWrite(ino))return 0;
    ino=LOCALINO(ino);
    if(!inode(ino,node,0)||MODE(node)!=0x81a4)return finishWrite(0);
    MODE(node)|=0111;
    if(header.flags&A_CALL)MODE(node)|=01000;
    return finishWrite(inode(ino,node,1));
}


/* Le noyau refuse les fichiers bruts et les tableaux tronqués. */
u8 executable(u16 ino,Exec *h){
    if(nodeRead(ino,0,h,sizeof(Exec))!=sizeof(Exec))return 0;
    return h->magic==OMAGIC&&h->entry==0x8000&&h->codeSize&&
        sizeof(Exec)+(u32)h->codeSize+h->data+(h->flags==1025?((u32)h->syms<<16):h->syms)+h->reloc==nodeSize(ino);
}
