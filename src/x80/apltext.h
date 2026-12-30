/* Sequential and fixed-length text streams, shared by CSW and KSW. The first three
 * bytes and the buffer at offset 432 are also used by applegate.s.
 * A handle is checked against its full name before each VFS operation.
 * There is no guest pointer in the saved state. */
#define CHANNELS 4
#define SECTOR_IO ((u8*)0xba00)
typedef struct {
    u16 ino;
    u32 pos;
    u16 width;
    u8 cr;
    char name[96];
} Channel;
typedef struct {
    u8 direction,used,available,active,reading,cr,error;
    Channel files[CHANNELS];
    u32 boundary;
} Streams;
static Streams streams;
/* Shared sector layout: first 432 bytes for handles, last 80 for data.
 * Keep these two constants in sync with bytes and writeChar in the gate. */
#define RECORDS 432
#define PAYLOAD (512-RECORDS)
typedef char streams_fit[RECORDS+1-sizeof(Streams)];
static u8 payload[PAYLOAD];
#define targetName ((char*)0xba00) /* unused during RENAME after input copy */

static char *filename(char *s){
    char *end;
    while(*s==' ')s++;
    end=s+strlen(s);
    while(end>s&&end[-1]==' ')*--end=0;
    if(*s=='"'&&end>s+1&&end[-1]=='"'){s++;*--end=0;}
    return s;
}
static u8 ordinary(u16 ino){
    return ino&&ino<32768u&&(vol->mode(ino)&REGULAR)&&!(vol->mode(ino)&0111);
}
static u8 writable(u16 ino){
    return ordinary(ino)&&(vol->mode(ino)&0200);
}
/* A native catalog refresh may renumber every file. Resolve open
 * channels by canonical name again before using the current VFS view. */
static u8 nativeKind(u16 ino){
    u8 k;
    if(ino<=16384||ino>=32768u)return 0;
    k=MKIND[MSERIAL(ino)];
    return k==3?0:k;
}
static u8 pending;
static u8 named(char *name){
    u8 i;
    for(i=0;i<CHANNELS;i++)
        if(streams.files[i].ino&&!strcmp(name,streams.files[i].name))break;
    return i;
}
static u8 valid(Channel *f){
    u16 ino=vol->find(f->name);
    if(nativeKind(f->ino)&&nativeKind(ino)&&MSERIAL(ino)==MSERIAL(f->ino))
        f->ino=ino;
    return f->ino&&f->ino==ino&&ordinary(ino);
}
/* Resolve the mount even when a new leaf is absent. Reject names
 * that cannot round-trip through the 14-character VFS namespace. */
static u16 parentOf(char *s){
    char *slash=strrchr(s,'/');
    u16 dir;
    if(!slash||!slash[1]||strlen(slash+1)>14)return 0;
    *slash=0;dir=vol->find(*s?s:"/");*slash='/';
    return dir;
}
static u8 legalLeaf(char *s,u8 kind){
    if(!s||!*s)return 0;
    for(;*s;s++){
        if(*s>='a'&&*s<='z')*s-=32;
        if((*s<'A'||*s>'Z')&&(*s<'0'||*s>'9')&&*s!='.'&&
           !(kind==4&&*s=='_'))return 0;
    }
    return 1;
}
static u8 queueText(u8 op,u16 ino,u16 dir,u16 length){
    u8 slot=MSERIAL(dir),kind=nativeKind(dir);
    char *leaf=strrchr(path,'/');
    if(!leaf||(kind!=2&&kind!=4)||(kind==4&&MEND[slot]!=995+INDEXSPAN))return 0;
    if(!legalLeaf(++leaf,kind)||*leaf<'A'||*leaf>'Z')return 0;
    if(ino&&(!ordinary(ino)||MSERIAL(ino)!=slot))return 0;
    /* Avoid a writer overlay just to select a writable text stream.
     * This is only a hint from a successful mount. A missing hint uses
     * the full check. No byte is written without native verification. */
    if(op==TXT_CHECK){
        u16 node=LOCALINO(ino)-1;
        *os->drive=0;
        if(os->block(1,MBASE[slot]+(node>>3),SECTOR_IO)&&
           SECTOR_IO[64*(node&7)+50]==0x57)return 1;
    }
    JOB->dir=dir;JOB->old=ino;JOB->length=length;
    JOB->aux=0;JOB->text=op;pending=kind;MSLOT=slot;
    return 1;
}
/* POSITION on sequential files advances from the logical cursor, not
 * the end of the read-ahead buffer. Treat CRLF as a single delimiter. */
static u8 skipLines(Channel *f,u16 count){
    u32 size=vol->size(f->ino);
    u16 i,n;
    while(count||f->cr){
        if(f->pos>=size)return !count;
        n=size-f->pos>PAYLOAD?PAYLOAD:(u16)(size-f->pos);
        if(vol->read(f->ino,f->pos,payload,n)!=n)return 0;
        for(i=0;i<n;i++){
            if(f->cr){
                f->cr=0;
                if(payload[i]==10){f->pos++;if(!count)return 1;continue;}
                if(!count)return 1;
            }
            f->pos++;
            if(payload[i]==13||payload[i]==10){
                f->cr=payload[i]==13;
                if(!--count&&!f->cr)return 1;
            }
        }
    }
    return 1;
}
static u8 recordNumber(char *s,u16 *value){
    u32 v=0;
    s=filename(s);
    if(!*s)return 0;
    while(*s){
        if(*s<'0'||*s>'9')return 0;
        v=v*10+(*s++-'0');
        if(v>65535UL)return 0;
    }
    *value=v;
    return 1;
}
static const char *moveText(u8 op){
    Channel *f=streams.files+streams.active;
    u16 n;
    u32 remain;
    if(!valid(f))return "?FILE CHANGED";
    if(op==1){
        n=streams.used;
        if(streams.direction!=1)return "?NOT WRITABLE";
        remain=vol->size(f->ino);
        if(f->width&&f->pos+n>streams.boundary)return "?RECORD OVERFLOW";
        if(nativeKind(f->ino)){
            if((!f->width&&remain!=f->pos)||remain>65535UL||f->pos>65535UL-n)return "?FILE CHANGED";
            strcpy(path,f->name);
            if(remain<f->pos+n)remain=f->pos+n;
            if(!queueText(TXT_ADD,f->ino,f->ino,(u16)remain))return "?NOT WRITABLE";
            JOB->dir=(u16)f->pos;JOB->aux=n;memcpy(JOB->tail,payload,n);
            streams.used=0;f->pos+=n;
            return "";
        }
        if(!writable(f->ino))return "?NOT WRITABLE";
        /* V7 rejects writes beyond EOF. Explicitly fill the gap. */
        while(remain<f->pos){
            u16 gap=f->pos-remain>512?512:(u16)(f->pos-remain);
            memset(SECTOR_IO,0,gap);
            if(vol->write(f->ino,remain,SECTOR_IO,gap)!=gap)return "?WRITE ERROR";
            remain+=gap;
        }
        if(vol->write(f->ino,f->pos,payload,n)!=n)return "?WRITE ERROR";
        f->pos+=n;
        streams.used=0;
        return "";
    }
    if(streams.direction!=128)return "?NOT READING";
    remain=vol->size(f->ino);
    if(f->width&&remain>streams.boundary)remain=streams.boundary;
    if(f->pos>=remain)return "?END OF DATA";
    remain-=f->pos;
    n=remain>PAYLOAD?PAYLOAD:(u16)remain;
    if(vol->read(f->ino,f->pos,payload,n)!=n)return "?READ ERROR";
    if(f->width){
        u16 j=0;
        while(j<n&&payload[j])j++;
        if(!j)return "?END OF DATA";
        n=j;
    }
    streams.available=n;
    streams.reading=1;
    return "";
}
static const char *textFile(void){
    char *verb=JOB->verb,*arg=JOB->arg,*dest=0;
    u16 ino,dir,value=0;
    u8 position,option=0;
    u8 kind,i,opening,closing,rd,wr,append,del,renameFile;
    Channel *f;
    /* Charge only the consumed part of a previous read-ahead. */
    if(streams.reading){
        streams.files[streams.active].pos+=streams.used;
        streams.files[streams.active].cr=streams.cr;
        streams.used=streams.available=streams.reading=0;
    }
    if(*verb==1||*verb==2)return moveText(*verb);
    opening=!strcmp(verb,"OPEN");closing=!strcmp(verb,"CLOSE");
    rd=!strcmp(verb,"READ");wr=!strcmp(verb,"WRITE");
    append=!strcmp(verb,"APPEND");del=!strcmp(verb,"DELETE");
    renameFile=!strcmp(verb,"RENAME");
    position=!strcmp(verb,"POSITION");
    if(!(position||opening||closing||rd||wr||append||del||renameFile))return "?UNKNOWN COMMAND";
    if(closing&&!*arg){memset(&streams,0,sizeof(streams));return "";}
    if(renameFile){
        dest=strchr(arg,',');
        if(!dest)return "?FILE NAME";
        *dest++=0;
    }
    if(!renameFile&&(dest=strchr(arg,','))!=0){
        *dest++=0;
        dest=filename(dest);
        if(!*dest)return "?BAD OPTION";
        option=*dest++&0xdf;
        if(!recordNumber(dest,&value))return "?BAD OPTION";
        if(opening){
            if(option!='L'||!value)return "?BAD OPTION";
        }else if(option!='R'||!(rd||wr||position))return "?BAD OPTION";
    }
    arg=filename(arg);
    if(!*arg||strchr(arg,',')||!resolve(arg))return "?FILE NAME";
    i=named(path);
    if((option=='R'||position)&&(i==CHANNELS||(!position&&!streams.files[i].width)))
        return "?OPEN WITH L REQUIRED";
    ino=vol->find(path);
    if(closing){
        if(i==CHANNELS)return "?NOT OPEN";
        streams.files[i].ino=0;
        return "";
    }
    dir=parentOf(path);
    if(!dir)return "?FILE NAME";
    kind=nativeKind(dir);
    if(del||renameFile){
        if(i!=CHANNELS)return "?FILE BUSY";
        if(!ino)return "?FILE NOT FOUND";
        if(kind){
            if(renameFile){
                strcpy(targetName,path);
                dest=filename(dest);
                if(!*dest||strchr(dest,',')||!resolve(dest))return "?FILE NAME";
                if(vol->find(path))return "?FILE EXISTS";
                if(parentOf(path)!=dir)return "?SAME DIRECTORY ONLY";
                dest=strrchr(path,'/')+1;
                if(!legalLeaf(dest,kind)||*dest<'A'||*dest>'Z')return "?FILE NAME";
                strcpy((char*)JOB->tail,dest);
                strcpy(path,targetName);
            }
            return queueText(del?TXT_REMOVE:TXT_NAME,ino,dir,0)?"":"?NOT WRITABLE";
        }
        if(!writable(ino))return "?NOT WRITABLE";
        if(del)return vol->unlink(path,0)?"":"?DELETE ERROR";
        strcpy(targetName,path);
        dest=filename(dest);
        if(!*dest||strchr(dest,',')||!resolve(dest))return "?FILE NAME";
        if(vol->find(path))return "?FILE EXISTS";
        if(!os->link(targetName,path))return "?RENAME ERROR";
        if(vol->unlink(targetName,0))return "";
        vol->unlink(path,0);
        return "?RENAME ERROR";
    }
    if(i==CHANNELS){
        if(rd&&!ino)return "?FILE NOT FOUND";
        for(i=0;i<CHANNELS&&streams.files[i].ino;i++){}
        if(i==CHANNELS)return "?TOO MANY FILES";
        if(!ino&&kind){
            if(!queueText(TXT_NEW,0,dir,0))return "?NOT WRITABLE";
            ino=dir;  /* placeholder until the native index is refreshed */
        }else{
            if(!ino)ino=vol->create(path,0);
            if(!ordinary(ino))return "?CANNOT OPEN";
        }
        f=streams.files+i;
        f->ino=ino;f->width=0;f->pos=0;f->cr=0;
        strcpy(f->name,path);
    }else{
        f=streams.files+i;
        if(!valid(f))return "?FILE CHANGED";
    }
    if(opening){f->width=value;f->pos=0;f->cr=0;return "";}
    if(f->width){
        if(append)return "?BAD OPTION";
        if(option){
            u32 start=(u32)value*f->width;
            if(start+f->width>65535UL)return "?RECORD RANGE";
            f->pos=start;f->cr=0;
        }
        streams.boundary=f->pos+f->width-(f->pos%f->width);
        if(streams.boundary>65535UL)return "?RECORD RANGE";
        if(position)return "";
    }else if(position)return skipLines(f,option?value:1)?"":"?END OF DATA";
    streams.active=i;
    streams.used=streams.available=0;
    if(rd){streams.cr=f->cr;streams.direction=128;return "";}
    if(kind){
        if(append&&!pending&&vol->size(ino)>65535UL)return "?WRITE ERROR";
        if(!pending&&!queueText(wr&&!f->width?TXT_TRUNC:TXT_CHECK,ino,dir,0))return "?NOT WRITABLE";
    }else{
        if(!writable(ino))return "?NOT WRITABLE";
        if(wr&&!f->width&&!vol->truncate(ino))return "?WRITE ERROR";
    }
    f->cr=0;
    if(!f->width)f->pos=append&&ino!=dir?vol->size(ino):0;
    streams.direction=1;
    return "";
}
static u8 textCommand(void){
    const char *reply;
    JOB->move(0x1ae);
    memcpy(&streams,SECTOR_IO,sizeof(streams));
    memcpy(payload,SECTOR_IO+RECORDS,PAYLOAD);
    pending=0;
    reply=textFile();
    streams.error=0;
    if(*reply){
        streams.direction=0;
        /* DOS-compatible values for common ONERR handlers. */
        streams.error=8;
        if(!strcmp(reply,"?END OF DATA"))streams.error=5;
        if(!strcmp(reply,"?FILE NOT FOUND"))streams.error=6;
        if(!strcmp(reply,"?NOT WRITABLE"))streams.error=10;
        if(!strcmp(reply,"?TOO MANY FILES"))streams.error=1;
    }
    memcpy(SECTOR_IO,&streams,sizeof(streams));
    memcpy(SECTOR_IO+RECORDS,payload,PAYLOAD);
    JOB->move(0x2ae);
    strcpy((char*)SECTOR_IO,reply);
    return *reply||!pending?6:pending;
}
