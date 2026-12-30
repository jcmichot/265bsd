/* A foreground Applesoft session. Disk snapshots do not use the V7 cache,
 * which itself lives in the memory being borrowed. */
#include "lib.h"
#include "applefile.h"
#include "video.h"
#ifdef HIGH_BASIC
#define BASIC_START 0x4001
#define BASIC_EXE "/usr/local/bin/mystery"
#else
#define BASIC_START 0x0801
#define BASIC_EXE "/bin/applesoft"
#endif
extern void enterBasic(void);
extern u16 programEnd;
extern u8 wide,normalExit;
extern u8 interrupted,hasJobs,hasTimer;
static u16 host,guest;
/* Shared sector in the callback window. */
#define buf ((u8*)0xba00)
/* After EXIT the callback window is free for the last screen. */
#define display ((u8*)0xb100)
#define evenText ((u8*)0xbc00)
/* Only one foreground image can own the low RAMWorks windows. Bank 1
 * is used by preserve(), bank 8 contains tmpfs metadata. The 13 other
 * windows in banks 2..15 each supply fifteen 512-byte frames below $2000.
 * A suspended GNU session uses higher banks. Never borrow AUX0 here. */
static u8 inRAM,directIO;
static u16 modules[9];
extern u16 poolBase;
extern void *diskCall;
extern u8 poolBanks[16],cacheTags[4];
extern void guestPage(u16 operation);
extern void cachePages(u16 operation);
#define PROC_READY REG(0x68ff)
static u8 backing(u8 op,u16 block){
    u8 frame,bank;
    if(directIO){

        guestPage(((u16)op<<8)+2+2*(block-guest));

        return 1;
    }
    if(!inRAM)return os->block(op,block,buf);
    frame=block-host;
    bank=2+frame/15;
    if(bank>=8)bank++;
    os->aux(op,os->monitor->bankmap[bank],2+2*(frame%15),buf);
    return 1;
}
/* PROC, PROCEX and GUARD form 20 blocks. Publish the entire image
 * atomically. The kernel falls back to disk after a short read. */
static void primeScheduler(void){
    u8 i;
    if(!inRAM||!hasJobs)return;
    for(i=0;i<20;i++){
        if(!os->block(1,*os->swapBase-42+i,buf))return;
        os->aux(2,os->monitor->bankmap[2],0x20+2*i,buf);
    }
    PROC_READY=1;
}
extern char request[128];
static u8 snapshot(u16 first,u8 save){
    u8 p;
    for(p=2;p<192;p+=2){
        if(save)os->aux(1,0,p,buf);
        if(inRAM)backing(save?2:1,first++);
        else if(!os->block(save?2:1,first++,buf))return 0;
        if(!save)os->aux(2,0,p,buf);
    }
    return 1;
}
/* A failed restore cannot return safely. Ask for the system disk on
 * the main text page, without invoking the AUX-backed console driver. */
static void retryDisk(void){
    static const char message[]="CHECK SYSTEM DISK THEN PRESS RETURN";
    u8 j;
    REG(0xc051)=0;REG(0xc054)=0;REG(0xc00c)=0;
    for(j=0;message[j];j++)REG(0x400+j)=message[j]|128;
    while(REG(0xc000)!=141)if(REG(0xc000)&128)REG(0xc010)=0;
    REG(0xc010)=0;
}
static void restore(u16 first){
    /* Never resume the scheduler with a half-restored bank. */
    while(!snapshot(first,0))retryDisk();
}
/* Shared with applegate.s. 0 passes input to ROM, 1 returns text,
 * 2 installs, 3 runs, 4 continues a directory, 5 starts a CSW request. */
#define REPLY ((char*)0xba00)
#define CSW_REQUEST 5
extern u8 action;
static void command(void);
void fileCommand(void){
    u8 csw=action==CSW_REQUEST;
    u16 n;
    directIO=1;
    command();
    /* The output hook consumed PRINT's CR. Terminate nonempty replies
     * only. On LOAD and RUN the same buffer can contain binary data. */
    if(csw&&(action==1||action==CSW_REQUEST)){
        n=strlen(REPLY);
        if(n&&n<511&&REPLY[n-1]!=13){
            REPLY[n]=13;
            REPLY[n+1]=0;
        }
    }
    directIO=0;
}
void basicSlice(void){
    memset(cacheTags,0,4);
    memset(modules,0,sizeof(modules));
    if(!snapshot(guest,1)){interrupted=2;return;}
    restore(host);
    os->yieldCPU();
    hasJobs=*os->monitor->bg;
    while(!snapshot(host,1))retryDisk();
    restore(guest);
}
/* Check line pointers for the standard $0801 load address.
 * Validate the record chain before handing control to the interpreter. */
static u16 savedLength;
static u8 stage(u16 ino,u16 size,u8 store){
    u16 pos=0,n,i=1,block=guest+(BASIC_START/512-1),last=0,line=0,link=0;
    u8 phase=0,c;
    memset(buf,0,512);
    while(pos<size){
        n=512-i;if(n>size-pos)n=size-pos;
        if(ino){
            if(vol->read(ino,pos,buf+i,n)!=n)return 0;
        }else if(!backing(1,block++))return 0;
        for(;i<512&&pos<size;i++,pos++){
            c=buf[i];
            switch(phase){
            case 0:link=c;phase++;break;
            case 1:
                link|=(u16)c<<8;
                if(!link){
                    /* VARTAB can include a spare byte after NEW. Only
                     * the zero link belongs to the serialized program. */
                    if(!ino){savedLength=pos+1;return 1;}
                    phase=5;break;
                }
                if(link<=pos+BASIC_START||link>size+(BASIC_START-2))return 0;
                phase++;break;
            case 2:line=c;phase++;break;
            case 3:line|=(u16)c<<8;if(pos>3&&line<=last)return 0;
                last=line;phase++;break;
            case 4:if(!c){if(link!=pos+(BASIC_START+1))return 0;phase=0;}break;
            default:if(c)return 0;
            }
        }
        *os->drive=0;
        if(store&&!backing(2,block++))return 0;
        i=0;memset(buf,0,512);
    }
    return phase==5;
}
/* The gate and reply window remain in MAIN during a VFS callback.
 * Never retain a kernel pointer after resuming the interpreter. */
static char prefix[96],path[96];
static u16 offset;
#include "aplpath.h"
static void catalog(u16 ino){
    u32 size=vol->size(ino);
    char entry[17],*out=REPLY;
    u16 child,mode;
    while(offset<size){
        if(out>=REPLY+470){action=4;break;}
        if(offset>65519||vol->read(ino,offset,entry,16)!=16){
            strcpy(REPLY,"?DIRECTORY ERROR");return;
        }
        offset+=16;child=*(u16*)entry;entry[16]=0;
        if(!child||!strcmp(entry+2,".")||!strcmp(entry+2,".."))continue;
        /* Directory entries contain local inode numbers. Resolve by name
         * to retain mount routing and distinguish BAS from ordinary files. */
        if(strlen(path)+strlen(entry+2)+2<sizeof(path)){
            u8 n=strlen(path);
            if(n!=1)strcat(path,"/");
            strcat(path,entry+2);
            child=vol->find(path);path[n]=0;
            mode=child?vol->mode(child):0;
            strcpy(out,(mode&DIR)?"DIR ":appleType(child)==252?"BAS ":"    ");
            out+=4;
        }
        strcpy(out,entry+2);out+=strlen(out);*out++=13;
    }
    *out=0;
}
#include "aplsave.h"
extern u16 basicBounds[2];
/* Load only the selected filesystem writer. Rebuild catalog-backed views
 * before returning to the prompt, so LOAD sees the new file. */
/* Resolve once per uninterrupted foreground lease. */
static u16 module(u8 slot,const char *name){
    if(!modules[slot])modules[slot]=vol->find(name);
    return modules[slot];
}
static u8 saveImage(u16 length,u8 kind){
    u16 bridge=module(0,"/lib/aplbridge"),n;
    if(!bridge||vol->size(bridge)>1024)return 0;
    n=vol->size(bridge);
    JOB->api=os;JOB->modules=modules;
    JOB->kind=kind;JOB->tags=cacheTags;JOB->frames=cachePages;
    JOB->mainFile=inRAM?1:module(1,BASIC_EXE);
    JOB->writer=kind==7?module(8,"/lib/apltext"):kind==5?module(7,"/lib/aplvideo"):module(kind,kind==4?"/lib/apldos":kind==2?"/lib/aplsave":"/lib/aplv7");
    JOB->index=kind&1?0:module(kind==4?6:5,kind==4?"/lib/apldir":"/lib/aplindex");
    JOB->move=directIO?guestPage:0;
    JOB->length=length;
    JOB->slot=MSLOT;
    JOB->guest=guest;JOB->host=host;JOB->inRAM=inRAM;
    strcpy(JOB->path,path);
    if(!JOB->mainFile||!JOB->writer||(!(kind&1)&&!JOB->index)||!n||
       vol->read(bridge,0,BRIDGE,n)!=n)return 0;
    return ((u8 (*)(void))BRIDGE)();
}
static u8 saveBasic(u16 ino){
    char *slash=strrchr(path,'/');
    u16 dir,length;
    u32 old;
    if(!slash||!slash[1]||strlen(slash+1)>14||
       basicBounds[0]!=BASIC_START||basicBounds[1]<(BASIC_START+2)||
       basicBounds[1]>0xab01u)return 0;
    *os->drive=0;
    if(!stage(0,basicBounds[1]-BASIC_START,0))return 0;
    length=savedLength;
    *slash=0;dir=vol->find(*path?path:"/");*slash='/';
    if(!dir||!(vol->mode(dir)&DIR))return 0;
    if(dir>16384&&dir<32768u&&MKIND[MSERIAL(dir)]==2)return saveImage(length,2);
    if(dir>16384&&dir<32768u&&MKIND[MSERIAL(dir)]==4)return saveImage(length,4);
    if(dir>8192&&!(dir>16384&&dir<32768u&&MKIND[MSERIAL(dir)]==3))return 0;
    JOB->dir=dir;JOB->old=ino;
    if(ino){
        if(isDisk(ino)||!(vol->mode(ino)&REGULAR)||(vol->mode(ino)&0111))return 0;
        old=vol->size(ino);
        if(old&&(old>(0xab01UL-BASIC_START)||!stage(ino,(u16)old,0)))return 0;
    }
    return saveImage(length,3);
}
static void command(void){
    char *arg=request,*end;
    u8 cat,run,pref,save,status;
    u16 ino;
    u32 size;
    REPLY[0]=0;
    if(action==4){
        action=1;
        catalog(vol->find(path));return;
    }
    /* Action 5 marks a CR-terminated command sent through CSW. */
    while(*arg&&*arg!=' '){
        if(*arg>='a'&&*arg<='z')*arg-=32;
        arg++;
    }
    if(*arg==' ')*arg++=0;
    while(*arg==' ')arg++;
    JOB->address=0;JOB->text=0;
    cat=!strcmp(request,"CAT")||!strcmp(request,"CATALOG");
    pref=!strcmp(request,"PREFIX");
    run=!strcmp(request,"RUN");
    save=!strcmp(request,"SAVE");
    if(!save&&!cat&&!pref&&!run&&strcmp(request,"LOAD")){
        if(action!=CSW_REQUEST&&strcmp(request,"BLOAD")&&strcmp(request,"BSAVE"))return;
        action=1;
        JOB->verb=request;
        JOB->arg=arg;
        JOB->prefix=prefix;
        JOB->bounds=basicBounds;
        JOB->name=path;
        status=saveImage(request[1]=='S',request[0]=='B'?5:7);
        *os->drive=0;
        if(status==6)return; /* text overlay supplied the reply */
        if(status>=2&&status<=4)status=saveImage(JOB->length,status);
        *os->drive=0;
        if(JOB->text&&status!=1){
            /* Cancel redirection if the native writer or reindex failed. */
            guestPage(0x1ae);
            buf[0]=buf[1]=0;buf[6]=8;
            guestPage(0x2ae);
            strcpy(REPLY,"?TEXT I/O ERROR");
        }else strcpy(REPLY,status==1?"":"?SCREEN I/O ERROR");
        return;
    }
    if(action==CSW_REQUEST&&run){
        if(!*arg){
            programEnd=basicBounds[1];
            action=3;
            return;
        }
    }else if(run&&(!*arg||(*arg>='0'&&*arg<='9'))){
        /* Preserve the original RUN line-number syntax at the prompt. */
        return;
    }
    action=1;
    end=arg+strlen(arg);
    while(end>arg&&end[-1]==' ')*--end=0;
    if(*arg=='"'&&end>arg+1&&end[-1]=='"'){arg++;*--end=0;}
    if(pref&&!*arg){strcpy(REPLY,prefix);return;}
    if(save&&(!*arg||end[-1]=='/')){strcpy(REPLY,"?FILE NAME");return;}
    if(!resolve(arg)){strcpy(REPLY,"?AMBIGUOUS OR INVALID PATH");return;}
    ino=vol->find(path);
    if(save){
        status=saveBasic(ino);
        *os->drive=0;
        strcpy(REPLY,status==1?"SAVED":status==3?"?CHECK V7 DISK":status==2?"?INDEX ERROR":"?SAVE ERROR");
        return;
    }
    if(!ino){strcpy(REPLY,"?FILE NOT FOUND");return;}
    if(cat||pref){
        if(!(vol->mode(ino)&DIR)){strcpy(REPLY,"?NOT A DIRECTORY");return;}
        if(pref)strcpy(prefix,path);
        else{offset=0;catalog(ino);}
        return;
    }
    if(isDisk(ino)||!(vol->mode(ino)&REGULAR)||appleType(ino)==250)goto bad;
    size=vol->size(ino);
    if(size<2||size>(0xab01UL-BASIC_START)||!stage(ino,(u16)size,0))goto bad;
    /* A failed validation leaves the current BASIC program intact. */
    if(!stage(ino,(u16)size,1)){interrupted=2;return;}
    programEnd=BASIC_START+(u16)size;action=run?3:2;
    return;
bad:strcpy(REPLY,"?NOT AN APPLESOFT PROGRAM");
}

static u8 screenByte(u16 base,u8 col){
    if(!wide)return display[base+col];
    return (col&1?display:evenText)[base+(col>>1)];
}
static void replay(void){
    u8 row,n,j,c;
    u16 base;
    for(row=0;row<24;row++){
        base=128*(row&7)+40*(row>>3);
        for(n=wide?80:40;n&&(screenByte(base,n-1)&127)==32;n--){}
        if(!n)continue;
        for(j=0;j<n;j++){
            c=screenByte(base,j)&127;
            if(c<32)c+=64;
            putchar(c);
        }
        putchar(10);
    }
}
int program(int argc,char **argv){
    u16 ino,b;
    u32 size;
    u8 old,p,ok=0;
    host=*os->swapBase-INDEXSTART-XBLOCKS-2*VIDEO_BLOCKS;
    guest=host+VIDEO_BLOCKS;
#ifdef HIGH_BASIC
    /* Keep the high BASIC program and its DATA records on the private
     * disk snapshot path, even when RAMWorks windows are available. */
    inRAM=0;
#else
    inRAM=*os->banks>=16;
#endif
    poolBase=host;
    diskCall=(void*)os->block;
    if(inRAM)memcpy(poolBanks,os->monitor->bankmap,16);
#ifdef HIGH_BASIC
    if(argc!=1)goto bad;
    strcpy(path,"/usr/local/applesoft/mystery/LAUNCH.BAS");
#else
    if(strlen(os->cwdName)>=sizeof(prefix))return 1;
    strcpy(prefix,os->cwdName);
    if(argc>2){puts80("usage: basic [file]");return 2;}
    if(argc==1){
        programEnd=0;
        goto ready;
    }
    if(!resolve(argv[1]))goto bad;
#endif
    /* Change the guest prefix only. The parent shell keeps its cwd. */
    strcpy(prefix,path);
    p=strrchr(prefix,47)-prefix;
    prefix[p?p:1]=0;
    ino=vol->find(path);
    if(!ino||isDisk(ino)||!(vol->mode(ino)&REGULAR)||appleType(ino)==250)goto bad;
    size=vol->size(ino);
    if(size<2||size>(0xab01UL-BASIC_START))goto bad;
    if(!stage(ino,(u16)size,1)){
        *os->drive=0;
        puts80("applesoft: I/O");return 1;
    }
    programEnd=BASIC_START+(u16)size;
ready:
    if(!acquireVideo(VTEXT|VHGR|VHGR2|VAUX)){puts80("applesoft: busy");return 1;}
    old=*os->uncached;*os->uncached=1;
    hasTimer=RTC->active;hasJobs=*os->monitor->bg;
    primeScheduler();
    if(snapshot(host,1)){
        for(p=2;p<176;p+=2){
            b=guest+(p>>1)-1;
            if(p>=BASIC_START/256&&((u16)p<<8)<programEnd){
                if(!backing(1,b))break;
            }else memset(buf,0,512);
            os->aux(2,0,p,buf);
        }
        if(p==176){
            /* The unused top four AUX pages hold the even text columns
             * while the host screen occupies AUX $0400 during exchange. */
            memset(buf,0xa0,512);
            os->aux(2,0,0xbc,buf);os->aux(2,0,0xbe,buf);
            enterBasic();
            if(wide){
                os->aux(1,0,0xbc,evenText);os->aux(1,0,0xbe,evenText+512);
            }
            os->aux(1,0,4,display);os->aux(1,0,6,display+512);
            ok=1;
        }
        restore(host);
    }
    *os->uncached=old;
    PROC_READY=0;
    releaseVideo();
    if(!ok||interrupted==2){puts80("applesoft: snapshot failure");return 1;}
    if(interrupted==3){puts80("applesoft: incompatible ROM");return 1;}
    if(!normalExit)replay();
    if(interrupted==4){puts80("applesoft: restricted operation");return 1;}
    if(interrupted){puts80("applesoft: interrupted");return 130;}
    return 0;
bad:puts80("applesoft: bad program");return 1;
}
