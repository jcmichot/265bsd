/* Le module d'édition est remplacé par PROC lors d'un passage en arrière-plan.
 * La ligne et le brouillon restent dans le noyau. Trois entrées par bloc AUX. */
extern char vars[24][48];
static u8 histCount,histNext;
static void pollJobs(void){
    launch(line,4);
    if(!overlay(3)){text("EDITOR I/O ERROR"); for(;;){}}
}
#pragma code-name(push,"READLINE")
#pragma rodata-name(push,"READLINE")
#include "complete.inc"
#define HBUF ((char*)0x9c00)
static char *entry(u8 index,u8 save){
    char *s=HBUF+(index%3)*160;
    u8 page=0x50+2*(index/3);
    auxblock(1,0,page,HBUF);
    if(save){
        strcpy(s,line);
        auxblock(2,0,page,HBUF);
    }
    s[155]=0;return s;
}
static char *previous(u8 back){
    return entry((histNext+24-back)%24,0);
}
static void back(u8 n){
    pos-=n;
    if(serial)while(n--)serput(8);
}
static void input(void){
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
        RTC->consoleStarts++;
        RTC->systemState[1]=2;
        RTC->systemState[2]=1;
        histNext=histCount=0;
    }
    line[0]=0;
    for(;;){
        plot(at<n?0x20:0xdf);
        flush();
        if(background&&!serial&&!(REG(0xc000)&128)){
            before=pos;pollJobs();
            if(pos!=before){
                if(pos%80)emit(10);
                text(bash.mode?"bash$ ":"# ");text(line);back(n-at);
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
        plot(at<n?(line[at]|128):0xa0);
        old=n;from=at;
        /* EOF on an empty line follows the same path as exit. */
        if(c==4&&!n){strcpy(line,"exit");emit(10);return;}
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
        else if(c==12){clearVideo();text(bash.mode?"bash$ ":"# ");from=old=0;}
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
    if(!strcmp(line,"history")){
        for(i=histCount;i;i--){number(histCount-i+1);text("  ");text(previous(i));emit(10);}
        *line=0;
    }else if(!strcmp(line,"history -c")){
        histNext=histCount=0;*line=0;
    }else if(*line&&(!histCount||strcmp(line,previous(1)))){
        entry(histNext,1);
        histNext=(histNext+1)%24;
        if(histCount<24)histCount++;
    }
}
#pragma rodata-name(pop)
#pragma code-name(pop)
