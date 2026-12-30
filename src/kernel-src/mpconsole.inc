/* Dedicated foreground MP1 host for the init-owned console PID.
 * An invocation owns one line. History and the environment outlive it.
 * The regular scheduler borrows the same address range between keys. */
#pragma code-name(push,"CONSOLE")
#pragma rodata-name(push,"CONSOLE")
#define offer mpOffer
#define scanNames mpScan
#define complete mpComplete
#include "complete.inc"
#undef HBUF
#define HBUF ((char*)0xa000)
#define entry mpEntry
#define previous mpPrevious
#define remember mpRemember
#define back mpBack
#include "history.inc"
extern u8 pid,runBank,groups[];
#define EDIT ((char*)0x9b00)
#define POINT REG(0x9ba0)
#define DEPTH REG(0x9ba1)
#define JOBID REG(0x9ba2)
#define JOB ((char*)0x9bb0)
static u8 guardLoad(void){
    return io(1,swapStart-24,(void*)0x6b00)&&io(1,swapStart-23,(void*)0x6d00);
}
static u8 jobInfo(void){
    u8 i,j;
    for(i=JOBID;i<maxproc;i++){
        if(!tasks[i].state||tasks[i].parent)continue;
        for(j=0;j<i;j++)
            if(tasks[j].state&&groups[j]==groups[i])break;
        if(j<i)continue;
        JOBID=i+1;
        JOB[15]=groups[i];
        JOB[0]=publicPid[i];JOB[1]=tasks[i].state;
        memcpy(JOB+2,tasks[i].name,12);JOB[14]=0;
        return JOBID;
    }
    return 0;
}
static u8 readKey(void){
    u8 c;
    u16 before;
    while(background&&!serial&&!(REG(0xc000)&128)){
        before=pos;
        saveVars(1);
        cooperate();
        saveVars(2);
        if(!guardLoad())return 255;
        if(pos!=before){
            if(pos%80)emit(10);
            text("bash$ ");text(EDIT);back(strlen(EDIT)-POINT);
        }
    }
    c=key();
    if(c==27&&serial){
        c=key();
        if(c!=91&&c!=79)return c|128;
        if(c==91||c==79){
            c=key();
            if(c=='A')return 16;
            if(c=='B')return 14;
            if(c=='C')return 6;
            if(c=='D')return 2;
            if(c=='H')return 1;
            if(c=='F')return 5;
        }
    }
    return c;
}
static const char consolePath[]="/bin/bash-2.05b",consoleError[]="bash: MP1 console error\n",magicMP[]="MP1";
void mpConsole(void){
    u8 saved=pid,bank=runBank,old=0,at=0,n,i,r,op=0;
    u16 ino=fs->find(consolePath);
    *line=0;
    if(!ino||fs->size(ino)<12304UL||
       fs->read(ino,0,(void*)0x8000,16)!=16||
       *(u16*)0x800e!=1025||fs->read(ino,16,(void*)0x8000,4096)!=4096||
       memcmp((void*)0x8003,magicMP,3))goto bad;
    memset((void*)0x9800,0,2048);
    REG(0x9ba3)=0x52;
    saveVars(2);
    if(!guardLoad())goto fail;
    for(;;){
        pid=runBank=0;
        run();
        op=REG(0x9f02);
        r=0;
        EDIT[155]=0;
        n=strlen(EDIT);
        if(POINT>n)POINT=n;
        if(!REG(0x9f00))goto fail;
        switch(op){
        case 0:break;
        case 81:
            i=REG(0x9f04);
            if(i>=4||fs->read(ino,4112UL+2048u*i,(void*)0x9000,2048)!=2048)goto fail;
            break;
        case 82:
            if(at==old&&POINT==n&&n==old+1)emit(EDIT[old]);
            else if(old||n){
                back(at);text(EDIT);
                for(i=n;i<old;i++)emit(32);
                back((old>n?old:n)-POINT);
            }
            at=POINT;old=n;
            if(!serial)plot(at<n?32:0xdf);
            flush();
            r=readKey();
            if(r==255)goto fail;
            if(!serial)plot(at<n?(EDIT[at]|128):0xa0);
            break;
        case 83:
            text(EDIT+at);emit(10);
            strcpy(line,EDIT);remember();break;
        case 84:
            strcpy(line,EDIT);goto done;
        case 85:
            if(DEPTH&&DEPTH<=histCount){strcpy(EDIT,previous(DEPTH));r=1;}
            break;
        case 86:
            strcpy(line,EDIT);POINT=complete(POINT,n);strcpy(EDIT,line);break;
        case 87:r=jobInfo();break;
        case 88:text(EDIT);break;
        case 89:clearVideo();text("bash$ ");at=old=0;break;
        case 90:strcpy(EDIT,line);break;
        default:goto fail;
        }
        REG(0x9f03)=r;
    }
fail:
    *line=0;
done:
    saveVars(1);pid=saved;runBank=bank;
    if(op==84)return;
bad:
    text(consoleError);bash.mode=0;
}
#pragma rodata-name(pop)
#pragma code-name(pop)
