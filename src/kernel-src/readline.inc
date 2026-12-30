#include <stdlib.h>
/* Le module d'édition est remplacé par PROC lors d'un passage en arrière-plan.
 * La ligne et le brouillon restent dans le noyau. Trois entrées par bloc AUX. */
extern char vars[24][48];
static u8 histCount,histNext;
#pragma bss-name(push,"TASKDATA")
static u8 bashEntryDepth;
#pragma bss-name(pop)
static void pollJobs(void){
    launch(line,4);
    if(!overlay(3)){text("EDITOR I/O ERROR"); for(;;){}}
}
#pragma code-name(push,"READLINE")
#pragma rodata-name(push,"READLINE")
#include "complete.inc"
#pragma rodata-name ("READLINE")
#define HBUF ((char*)0x9c00)
#include "history.inc"
#include "x80/identity_vars.h"
static const char leaveShell[]="exit";
static const char colName[]="COLUMNS=80",rowName[]="LINES=24";
static const char termApple[]="TERM=apple80",termUltra[]="TERM=ultraterm",termSerial[]="TERM=vt100";
static void terminalVars(void){
    if(strlen(pathbuf)<44 && attributes[9]==1 && (!*vars[9]||!strncmp(vars[9],"PWD=",4))){
        strcpy(vars[9],"PWD=");strcat(vars[9],pathbuf);
    }
    /* The native console does not need two divisions per prompt. */
    strcpy(vars[0],colName);if(REG(0xe063)!=80)utoa(REG(0xe063),vars[0]+8,10);
    strcpy(vars[1],rowName);if(REG(0xe064)!=24)utoa(REG(0xe064),vars[1]+6,10);
    strcpy(vars[2],!serial?termApple:serial==1?termUltra:termSerial);
}
static const char default6[]="SHELL=/bin/sh";
static const char default7[]="TMPDIR=/tmp";
static const char default8[]="HOSTNAME=";
static void basicInput(void){
    u8 n=0,c,at=0,depth=0,old,i,from,draft=0;
    u16 before;
    /* Init supervises the console independently of the swap slots.
     * Reserve a new public PID and reparent surviving background jobs. */
    if(!RTC->systemState[2]){
        for(i=0;i<maxproc;i++)if(tasks[i].state&&!tasks[i].parent){
            tasks[i].parent=255;RTC->adopted++;
        }
        do{
            if(++lastPid==255)lastPid=8;
            for(i=0;i<maxproc;i++)if(tasks[i].state&&publicPid[i]==lastPid)break;
        }while(i<maxproc||lastPid==RTC->consolePid);
        RTC->consolePid=lastPid;
        if(RTC->consoleStarts){memset(vars,0,sizeof(vars));RTC->lastJob=0;}
        /* The last slot survives the GUARD overlay. Reset it on respawn. */
        if(RTC->consoleStarts)strcpy(vars[23],"PATH=/bin:/usr/bin:/usr/local/bin");
        strcpy(vars[6],default6);
        strcpy(vars[7],default7);
        strcpy(vars[8],default8);
        i=fs->read(fs->find("/etc/hostname"),0,vars[8]+9,38);
        if(i>38)i=0;
        while(i && vars[8][8+i]<=32)i--;
        vars[8][9+i]=0;
        memset(attributes,0,24);
        memset(attributes,1,10);
        attributes[23]=1;
        RTC->consoleStarts++;
        RTC->systemState[1]=2;
        RTC->systemState[2]=1;
        histNext=histCount=0;
    }
    /* Refresh once on submission, after any polling or terminal resize. */
    line[0]=0;
    for(;;){
        if(!serial)plot(at<n?0x20:0xdf);
        flush();
        if(background&&!serial&&!(REG(0xc000)&128)){
            before=pos;pollJobs();
            if(pos!=before){
                if(pos%80)emit(10);
                text(bash.mode?"bash$ ":CURRENT.uid?"$ ":"# ");text(line);back(n-at);
            }
            continue;
        }
        c=key();
        /* Séquences VT100 en mode normal et application. */
        if(c==27&&serial){
            c=key();
            if(c=='['||c=='O'){
                c=key();
                if(c=='A')c=16;else if(c=='B')c=14;
                else if(c=='C')c=6;else if(c=='D')c=2;
                else if(c=='H')c=1;else if(c=='F')c=5;
                else c=0;
            }
        }
        if(!serial)plot(at<n?(line[at]|128):0xa0);
        old=n;from=at;
        /* EOF on an empty line follows the same path as exit. */
        if(c==4&&!n){strcpy(line,"exit");emit(10);break;}
        if(c==3||c==13){
            text(line+at);
            if(c==3){line[0]=0;text("^C");}
            emit(10);break;
        }
        if(c==11&&(serial||at<n))c=15;
        if(c==9){at=complete(at,n);n=strlen(line);}
        else if(c==16||c==11||c==14||c==10){
            if(c==16||c==11){
                if(depth==histCount)continue;
                if(!depth){strcpy(history,line);draft=at;}
                depth++;
            }else if(depth)depth--;else continue;
            strcpy(line,depth?previous(depth):history);
            n=strlen(line);at=depth?n:draft;
        }else if(c==1)at=0;
        else if(c==5)at=n;
        else if(c==2||c==8){if(at)at--;}
        else if(c==6||c==21){if(at<n)at++;}
        else if(c==12){clearVideo();text(bash.mode?"bash$ ":CURRENT.uid?"$ ":"# ");from=old=0;}
        else if(c==4||c==127||c==23||c==24){
            i=at;
            if(c==4){if(at==n)continue;i++;}
            else if(c==127){if(!at)continue;at--;}
            else if(c==23){
                while(at&&line[at-1]==' ')at--;
                while(at&&line[at-1]!=' ')at--;
            }else at=0;
            memmove(line+at,line+i,n-i+1);n-=i-at;
        }else if(c==15){n=at;line[n]=0;}
        else if(c>=32&&n<155){
            if(at==n){line[n++]=c;line[n]=0;at=n;emit(c);continue;}
            memmove(line+at+1,line+at,n-at+1);
            line[at++]=c;n++;
        }else continue;
        back(from);text(line);
        for(i=n;i<old;i++)emit(32);
        back((old>n?old:n)-at);
    }
    identityVars((char*)vars,attributes,&CURRENT);
    terminalVars();
    remember();
}
/* Tail transfer: MP1 replaces the entire editor window. */
static u8 installConsole(void){
    u8 i;
    identityVars((char*)vars,attributes,&CURRENT);
    terminalVars();
    active=0;
    for(i=0;i<15;i++)
        if(!io(1,swapStart-163+i,(void*)(0xa200u+512u*i)))return 0;
    return 1;
}
void mpConsole(void);
static void input(void){
    if(bash.mode&&bashVersion[0]=='2'&&installConsole()){
        __asm__("jmp _mpConsole");
    }
    if(!bash.mode)bashEntryDepth=suDepth;
    basicInput();
    /* An su entered inside interactive Bash returns to that Bash.
     * An su made before Bash remains active on leaving the interpreter. */
    if(bash.mode && bashVersion[0]=='1' && suDepth>bashEntryDepth &&
       !strcmp(line,leaveShell) && !groupPresent()){
        --suDepth;
        cwd=2;pathbuf[0]='/';pathbuf[1]=0;
        line[0]=0;
    }
}
#pragma rodata-name(pop)
#pragma code-name(pop)
