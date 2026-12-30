/* Chaque symbole CMD_... produit un fichier séparé. Les fonctions
 * partagées sont sélectionnées à la compilation, jamais par argv[0]. */
#include "lib.h"
#if defined(CMD_write)||defined(CMD_append)||defined(CMD_cp)
#include "proput.h"
#endif
#define text(s) outs(s)
#define emit(c) putchar(c)
#define number(n) dec80((u16)(n),1)
#define io(op,b,p) os->block(op,b,p)
#define swapStart (*os->swapBase)
#define fs vol
#define linkfile(a,b) os->link(a,b)
#define storefile os->save
#define groupPresent() os->busy()
#define fsStage (*os->stage)
#define readOnly (*os->locked)
#if defined(CMD_mount) || defined(CMD_df) || defined(CMD_umount)
#include "media.h"
#include "multi.h"
#include "tmpfs.h"
#ifdef VFS_REMOTE
#define REMOTE_SLOT(i) (MKIND[i]==5 || MKIND[i]==6)
#endif
static char *proName(void){
    static char name[]="/dev/fds1d1";
    static char hd[]="/dev/hd2";
#ifdef VFS_REMOTE
    if(REMOTE_SLOT(MSLOT))return MKIND[MSLOT]==5?"smbxfs":"nfs";
#endif
    if(proDrive==127)return "tmpfs";
    if(proDrive<64||proDrive==128){
        hd[7]=proDrive==128?'2':'2'+proDrive;
        return hd;
    }
    name[8]='1'+(proDrive-64)/2;
    name[10]='1'+(proDrive&1);
    return name;
}
#endif
#include "fstab.h"
#define driveError (*os->error)
#define errorBlock (*os->lastBlock)
#define failed result
static u8 result;
#if defined(CMD_df) || defined(CMD_mount)
/* La console ne développe pas les tabulations. */
static void field(const char *s,u8 width){
    text(s);
    while(width>strlen(s)){emit(' ');width--;}
}
#endif
#ifdef CMD_df
static u8 h,inodes;
static void amount(u16 blocks){
    u32 t;
    if(!h){dec80(blocks,9);return;}
    if(blocks<2){dec80(blocks*512,8);emit('B');return;}
    t=blocks<2048?(u32)blocks*5:((u32)blocks*10+1024)/2048;
    dec80(t/10,4);emit('.');number(t%10);
    text(blocks<2048?"KiB":"MiB");
}
static void percent(u16 total,u16 free){
    dec80(((u32)(total-free)*100+total-1)/total,4);emit('%');
}
static void row(const char *dev,u16 total,u16 avail,u16 nodes,u16 unused,const char *path){
    field(dev,12);
    if(h||!inodes){
        amount(total);amount(total-avail);amount(avail);percent(total,avail);
    }
    if(inodes){
        if(nodes){
            dec80(nodes,7);dec80(nodes-unused,6);dec80(unused,6);
            percent(nodes,unused);
        }else text("      -     -     -    -");
    }
    emit(' ');puts80(path);
}
static u8 volume(const char *device,const char *path,u8 drive,u8 prodos){
    u8 *buf=(u8*)0xb000;
    u16 bitmap,total,i,free=0,nodes=0,unused=0;
    *os->drive=drive;
    if(prodos==4){
        /* The mount snapshot records space in DOS sectors. */
        *os->drive=0;
        if(!io(1,MBASE[MSLOT],buf))goto bad;
        total=280;free=MW(buf+4)/2;
    }else if(prodos){
        if(!io(1,2,buf))goto bad;
        bitmap=*(u16*)(buf+39);total=*(u16*)(buf+41);
        if(bitmap<3||bitmap>=total)goto bad;
        for(i=0;i<total;i++){
            if(!(i&4095)&&(bitmap>=total||!io(1,bitmap++,buf)))goto bad;
            if(buf[(i>>3)&511]&(128>>(i&7)))free++;
        }
    }else{
        if(!io(1,1,buf))goto bad;
        total=*(u16*)(buf+4);free=*(u16*)(buf+420);
        nodes=(*(u16*)buf-2)*8;unused=*(u16*)(buf+422);
        if(!total||free>total||!nodes||unused>nodes)goto bad;
    }
    *os->drive=0;
    row(device,total,free,nodes,unused,path);
    return 0;
bad:
    *os->drive=0;text("df: cannot read ");puts80(device);return 1;
}
#endif

#ifdef CMD_fsck
#include "scan.inc"
#elif defined(CMD_diskerr) || defined(CMD_diskcheck)
#include "diskdiag.inc"
#elif defined(CMD_write) || defined(CMD_append)
#include "editfile.inc"
#elif defined(CMD_cp) || defined(CMD_mv)
#include "copy.inc"
#endif

#ifdef CMD_cards
#include "cards.inc"
#endif
int program(int argc,char **argv){
    char *arg=os->arguments;
#if defined(CMD_mount)||defined(CMD_umount)||defined(CMD_df)
    u8 mi;
#endif
#ifdef CMD_fsck
    u8 repair=!strcmp(arg,"-y"),slot;
     recover=!strcmp(arg,"-R");
    if(!recover&&*arg&&!repair&&strcmp(arg,"-n")){puts80("usage: fsck [-n|-y|-R]");return 2;}
    for(slot=0;slot<MCOUNT&&!MROOT[slot];slot++);
    if((recover||repair)&&(os->ids[*os->suDepth].uid||readOnly||groupPresent()||slot<MCOUNT||*os->destination)){
        puts80("fsck: busy or read only");return 1;
    }
    result=!checkVolume()||!checkNames(repair);
    if(!result&&total)result=!reclaim();
    puts80(result?"FSCK ERROR":"FSCK OK");
#elif defined(CMD_df)
    u8 all,root=0,aux=0,selected[MCOUNT];
    u16 ino;
    char *path;
    memset(selected,0,sizeof(selected));
    h=inodes=0;
    while(*arg=='-'){
        arg++;
        if(!*arg||*arg==' ')goto usage;
        if(*arg=='-'&&(!arg[1]||arg[1]==' ')){
            arg++;
            while(*arg==' ')arg++;
            break;
        }
        while(*arg&&*arg!=' '){
            if(*arg=='i')inodes=1;
            else if(*arg=='h')h=1;
            else goto usage;
            arg++;
        }
        while(*arg==' ')arg++;
    }
    /* Resolve each operand through V7 before reading any superblocks.
     * Secondary inode handles encode the mount slot in bits 10..13. */
    all=!*arg;
    result=0;
    while(*arg){
        path=arg;
        while(*arg&&*arg!=' ')arg++;
        while(*arg==' ')*arg++=0;
        ino=fs->find(path);
        if(!ino){
            text("df: ");text(path);puts80(": not found");
            result=1;
        }else if(ino>=0x4000&&ino<0x8000u){
            selected[(ino>>10)&15]=1;
        }else if(ino>32770u){
            if(ino==32771u)root=1;
            else{
                for(mi=0;mi<MCOUNT;mi++)
                    if(loadPoint(mi)&&!strcmp(path,proName()))break;
                if(mi<MCOUNT)selected[mi]=1;
                else{ text("df: not mounted: ");puts80(path);result=1; }
            }
        }else{
            root=1;
            /* tmpfs also reserves space on the V7 root. */
            if(ino<=8192&&os->getinode(ino,mountPage,0)&&mountPage[51])aux=1;
        }
    }
    field("Filesystem",12);
    if(h||!inodes)text(h?"     Size     Used    Avail Use%":"   Blocks     Used    Avail Use%");
    if(inodes)text(" Inodes IUsed IFree  IU%");
    puts80(" Mount");
    if(all||root)result|=volume("/dev/hd1","/",0,0);
    for(mi=0;mi<MCOUNT;mi++)if((all||selected[mi])&&MROOT[mi]){
        if(!loadPoint(mi)){puts80("df: mount table read error");result=1;}
#ifdef VFS_REMOTE
        else if(REMOTE_SLOT(mi)){
            /* No capacity query is available for the read-only index. */
            field(proName(),12);
            if(h||!inodes)text("        -        -        -    -");
            if(inodes)text("      -     -     -    -");
            emit(' ');puts80(os->point);
        }
#endif
        else result|=volume(proName(),os->point,proDrive,*os->proMounted);
    }
    if(all||aux)poolInfo();
    return result;
usage:  puts80("usage: df [-hi] [path ...]");return 2;
#elif defined(CMD_write)
    edit(arg,0);
#elif defined(CMD_append)
    edit(arg,2);
#elif defined(CMD_save)
    strcat(arg,"\n");
    if(!storefile("note",arg,strlen(arg),0))return 1;
    puts80("SAVED");
#elif defined(CMD_cp) || defined(CMD_mv)
#ifdef CMD_mv
    result=!copyFile(arg,1);
#else
    result=!copyFile(arg,0);
#endif
    if(result)puts80("FILE ERROR");
#elif defined(CMD_ln)
    char *dst=strchr(arg,' ');
    if(!dst)return 2;
    *dst++=0;
    return !linkfile(arg,dst);
#elif defined(CMD_size)
    u16 i=vol->find(arg);
    if(!i){puts80("FILE ERROR");return 1;}
    dec80(vol->size(i),1);emit(10);
#elif defined(CMD_mkfile)
    u16 i,n;
    u32 offset=0;
    char *tail=strchr(arg,' ');
    u8 *buf=(u8*)0xb000;
    if(!tail)goto bad;
    *tail++=0;
    n=(u16)strtoul(tail,0,10);
    if(!n||n>65090u||vol->find(arg))goto bad;
    i=vol->create(arg,0);
    if(!i)goto bad;
    memset(buf,'Z',512);
    while(n--){
        buf[511]=(u8)(offset>>9);
        if(vol->write(i,offset,buf,512)!=512)goto bad;
        offset+=512;
    }
    dec80(offset,1);emit(10);return 0;
bad:
    puts80("FILE ERROR");return 1;
#elif defined(CMD_diskerr)
    diskerr();
#elif defined(CMD_diskcheck)
    diskcheck();
#elif defined(CMD_disk)
    text("BOOT SLOT ");number(REG(0x0883)>>4);
    text(" BLOCKS ");number(swapStart+SWAPBLOCKS);
    text(" SWAP ");number(swapStart);emit('-');number(swapStart+SWAPBLOCKS-1);emit(10);
#elif defined(CMD_pwd)
    puts80(os->cwdName);
#elif defined(CMD_umount)
    MREPLAY=0;
    for(mi=0;mi<MCOUNT;mi++)
#ifdef VFS_REMOTE
        if(loadPoint(mi)&&(!strcmp(arg,os->point)||
           (!REMOTE_SLOT(mi)&&!strcmp(arg,proName()))))break;
#else
        if(loadPoint(mi)&&(!strcmp(arg,os->point)||!strcmp(arg,proName())))break;
#endif
    if(mi==MCOUNT){puts80("not mounted");return 1;}
    if(MDRIVE[mi]==127){puts80("tmpfs: busy");return 1;}
    if((*os->cwd>16384&&MSERIAL(*os->cwd)==mi)||groupPresent()){
        puts80("device busy");return 1;
    }
    MROOT[mi]=MEND[mi]=0;
    *os->secondEnd=0;*os->proMounted=0;
#ifdef VFS_REMOTE
    if(REMOTE_SLOT(mi)){
        MBASE[mi]=0;MKIND[mi]=MDRIVE[mi]=0;
    }else
#endif
    remember(0,os->point,0,0);
    puts80("unmounted");
#elif defined(CMD_mount)
    u8 *b=(u8*)0xb600,rw=0;
    if(strcmp(arg,"-a"))MREPLAY=0;
    if(!strcmp(arg,"-a")){
        if(!restore())return 0;
        arg=request;
    }
    if(!strncmp(arg,"-o rw -t prodos ",16)){
        memmove(arg+10,arg+16,strlen(arg+16)+1);memcpy(arg,"prodos rw ",10);
    }
    if(!strncmp(arg,"-o rw -t v7 ",12)){arg+=12;rw=1;}
    if(!strncmp(arg,"-t ",3))arg+=3;
    if(!strncmp(arg,"-o ro -t dos33 ",15))arg+=9;
    if(!strncmp(arg,"-o rw -t dos33 ",15))memcpy(arg,"dos33 -o rw    ",15);
#ifdef VFS_REMOTE
    if(!strcmp(arg,"smbxfs")||!strcmp(arg,"nfs")){
        puts80(*arg=='s'?"usage: mount -t smbxfs -o ro,guest //host/share /smb":
                         "usage: mount -t nfs -o ro host:port/export /nfs");
        return 2;
    }
    /* The selector chooses the Ethernet backend. Both strings must
     * survive replacement of the X80 command. Keep "host port /path"
     * as the legacy /net syntax. */
    if(!strncmp(arg,"smbxfs ",7)||
       (!strncmp(arg,"nfs ",4)&&(strchr(arg,':')||arg[4]=='-'))){
        u8 smb=*arg=='s';
        arg+=smb?7:4;
        if(!*arg||strlen(arg)>=160){
            puts80("mount: missing or oversized network arguments");
            return 2;
        }
        memmove((char*)0x7100,arg,strlen(arg)+1);
        strcpy((char*)0x71a0,smb?"/bin/selsmb":"/bin/selnfs");
        os->arguments=(char*)0x7100;
        os->command=(char*)0x71a0;
        os->monitor->m->refresh=7;
        return 0;
    }
#endif
    if(!strncmp(arg,"dos33 ",6)){
        arg+=6;
        if(!strncmp(arg,"-o ro ",6))arg+=6;
        strcpy((char*)0x7100,arg);
        os->arguments=(char*)0x7100;
        os->command="/bin/dos33";
        os->monitor->m->refresh=7;
        return 0;
    }
    if(!strncmp(arg,"nfs ",4)||!strncmp(arg,"prodos ",7)){
        u8 network=*arg=='n';
        arg+=network?4:7;
        if(!*arg)return 2;
        strcpy((char*)0x7100,arg);
        os->monitor->m->refresh=network?8:9;
        return 0;
    }
    if(*arg){
        char *point;
        u16 dev,target,blocks,first;
        u8 drive;
        if(!strncmp(arg,"v7 ",3))arg+=3;
        if(!strncmp(arg,"-o rw ",6)){rw=1;arg+=6;}
        point=strchr(arg,' ');
        if(point)*point++=0;
        dev=!strcmp(arg,"hd2")?32772u:vol->find(arg);
        drive=selector(dev);
        if(!drive||groupPresent())return 1;
        if(!point&&drive==128){
            point="/hd2";
            if(!vol->find(point))vol->create(point,1);
        }
        if(!point||*point!='/'||strlen(point)>45)return 2;
        target=vol->find(point);
        if(target<=2||target==12||target==19||target==devDir||target>8192||target==*os->cwd||!(vol->mode(target)&DIR))return 1;
        if(!mediaRead(drive,1,b))return 1;
        first=MW(b);blocks=MW(b+4);
        if(first<3||first>1026||MW(b+2)||blocks<=first+1||
           (capacity65(drive)>1&&blocks>capacity65(drive))||memcmp(b+480,"B06!",4)||
           !mediaRead(drive,2,b)||!(MW(b+64)&DIR)){puts80("BAD VOLUME");return 1;}
        if(rw&&(first>129||!mediaRW(drive))){
            puts80("V7: need writable media and <=1016 inodes");return 1;
        }
        if(!reservePoint(drive,point))return 1;
        strcpy(os->point,point);*os->mountIno=target;proDrive=drive;
        *os->proMounted=0;*os->secondEnd=blocks;
        publishPoint();
        if(rw)MKIND[MSLOT]=3;
        remember(proName(),point,"v7",rw?"rw":"ro");
        if(MREPLAY){resumeMount();return 0;}
    }
    field("/dev/hd1",13);text("v7      /      ");puts80(*os->locked?"ro":"rw");
    puts80("ramfs        ramfs   /ram   rw");
    if(route(127)==MCOUNT)puts80("tmpfs        tmpfs   /tmp   rw");
    poolInfo();
    for(mi=0;mi<MCOUNT;mi++)if(loadPoint(mi)){
        field(proName(),13);
#ifdef VFS_REMOTE
        if(REMOTE_SLOT(mi))field(proName(),8);
        else
#endif
        field(MKIND[mi]==4?"dos33":*os->proMounted?"prodos":"v7",8);
        field(os->point,6);puts80((MKIND[mi]==2||MKIND[mi]==3||(MKIND[mi]==4&&MEND[mi]==995+INDEXSPAN))?" rw":" ro");
    }
    if(*os->nfsMounted)puts80("nfs          nfs     /net   ro");
#elif defined(CMD_cards)
    return inventory(arg);
#elif defined(CMD_swap)
    text("BANK ");number(*os->runs);text(" BLOCKS ");number(*os->contexts);
    text(" RELOC ");number(*os->relocs);emit(10);
    text("RAM ");number(*os->ramCount);text(" DISK ");number(*os->diskCount);emit(10);
#elif defined(CMD_cache)
    if(!strcmp(arg,"off"))*os->uncached=1;
    if(*os->uncached)text("OFF ");
    text("HITS ");number(*os->hitCount);text(" MISS ");number(*os->missCount);emit(10);
#elif defined(CMD_help)
#include "help.inc"
#else
#error Commande inconnue
#endif
    (void)argc;(void)argv;
    return result;
}
