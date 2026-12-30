/* Le moniteur ne recharge le shell qu'après le retour de la commande.
 * Un appel ne doit pas entrer dans le gestionnaire de processus à $a000. */
#include "x80/abi.h"
extern u8 inode(u16,u8*,u8);
extern u8 borrowed;
extern u8 native[];
extern u16 end2,poolSize,poolUsed;
extern u16 bankRuns,contextBlocks,relocated;
extern u8 _BSS_RUN__,_BSS_SIZE__,_TABLES_LAST__;
static Monitor info={110,TIMER,&maxproc,&counters,tasks,pages,mapped,bankmap,&slot,ip,
    &clockSlot,&serialSlot,&serial,tags,super,&reserved,&background,&irqTotal,rd,serget,0,(u16)&_TABLES_LAST__,sampleClock,native};
u8 mountedPro;
extern u16 mountIno;
extern u8 mountedNFS;
extern char vars[24][48];
extern u8 attributes[24],groups[];
#pragma bss-name(push,"TASKDATA")
Identity identities[9];
u8 suDepth;
#pragma bss-name(pop)
Xapi api={&fs,emit,text,inode,storefile,markexec,line,0,&pipein,&pipeLen,&output,&second,&sink,
    io,linkfile,groupPresent,pathbuf,&swapStart,&errorBlock,&ticks,
    &bankRuns,&contextBlocks,&relocated,&ramSwaps,&diskSwaps,&hits,&misses,
    &bankCount,&fsStage,&driveError,&readOnly,&noCache,legacyCards,&end2,
    plot,&borrowed,&pos,flush,key,auxblock,0,number,&bash,&info,&failed,&mountedPro,&mountedNFS,mountPath,&cwd,&csSlot,ip,mac,&mountIno,cooperate,&poolSize,&poolUsed,(char*)vars,attributes,groups,line,&suDepth,identities};
extern u8 wideCall(u16 ino,Exec *head);
static u8 extended(char *name,char *arg) {

    Exec h;
    u16 ino,n,obj;
    u8 chained=0;
nextpass:
    obj=0;
    if(!strcmp(name,"cp"))name="/lib/pcopy";
    ino=findCommand(name);
    n=ino?fs->mode(ino):0;
    if(!(n&REGULAR)||!(n&0111)){
        if(!chained)return 0;
        goto bad;
    }
    if(!(n&01000))return 0;
    if(!executable(ino,&h)||!(h.flags&A_CALL))goto bad;
    /* Le module de pile logicielle reste sur disque avec un W5100. */
    if((h.flags&A_NET)&&csSlot){
        ino=fs->find("/lib/csrt");
        if(!ino||!executable(ino,&h)||h.flags!=68)goto bad;
    }
    if(h.flags==68&&!csSlot)goto bad;
    if((h.flags&A_NET)&&!slot){text("W5100 ABSENT\n");failed=1;return 1;}
    if(h.flags&A_VM){
        obj=ino;ino=fs->find("/lib/c4rt");
        if(!ino||fs->size(obj)>1296||fs->size(obj)<26||!executable(ino,&h))goto bad;
    }
reload:
    active=0;
    api.command=name;api.arguments=arg;
    counters.x80++;
    info.residentEnd=(u16)&_BSS_RUN__+(u16)&_BSS_SIZE__;
    if(h.entry==0x7000){
        if(wideCall(ino,&h))failed=1;
        goto returned;
    }
    if((u32)h.codeSize+h.data+h.bss>16384UL)goto bad;
    n=h.codeSize+h.data;
    if(fs->read(ino,16,(void*)0x8000,n)!=n)goto bad;
    memset((void*)(0x8000u+n),0,16384u-n);
    /* Multi-bank ABI. The resident bootstrap is the only entry point.
     * Refuse before calling it, including on an exec from another pass. */
    if(h.flags==(A_MULTI|A_CALL)){
        if(n!=12288)goto bad;
        if(bankCount<REG(0x8006))goto nomem;
        *(u16*)0x8008=ino;
    }
    if(obj){
        n=fs->size(obj)-16;
        if(fs->read(obj,16,(void*)0x7100,n)!=n)goto bad;
    }
    /* The bank payload follows the resident image. Keep the task area,
     * V7 cache, PCC spool and bank 8 page directory untouched. */
    if(h.flags==(A_CALL|A_BANKED)){
        u8 page,bank;
        if(n!=4096||!h.reloc||(h.reloc&511)||h.syms)goto bad;
        for(page=0;page<(h.reloc>>9);page++){
            bank=2+(page>>3);
            if(bank>=8)bank++;
            if(bank>=bankCount)goto nomem;
            if(fs->read(ino,4112UL+512UL*page,(void*)0x9000,512)!=512)goto bad;
            REG(0x80ad)=bankmap[1]; /* scratch for the lexer window */
            REG(0x8010+(page>>3))=bankmap[bank];
            auxblock(2,bankmap[bank],0x10+2*(page&7),(void*)0x9000);
        }
    }

    /* emit peut signaler une erreur pendant l’appel. Lire failed après le retour. */
    if(((Xentry)0x8000)(&api))failed=1;
returned:
    /* Appel natif depuis une commande appel. Le contexte de reprise dans
     * la zone de travail survit au remplacement complet de $8000..$bfff. */
    /* time repasse par la répartition habituelle appel, BRK et commandes
     * résidentes. Ne pas traiter la cible comme un binaire BRK imposé. */
    if(counters.refresh==10){
        counters.refresh=0;
        launch(line,7);
        return 1;
    }
    if(counters.refresh==8||counters.refresh==9){
        char *module=counters.refresh==8?"/bin/nfs":"/lib/prodos";
        counters.refresh=0;
        if(!extended(module,(char*)0x7100))failed=shfail(module,NOTFOUND);
        return 1;
    }
    if(counters.refresh==7){
        counters.refresh=0;
        /* Fin de passe. Le module suivant lit ses paramètres hors overlay. */
        name=api.command;arg=api.arguments;
        chained=1;
        goto nextpass;
    }
    /* La sonde recouvre le programme appelant. Le recharger une seule fois. */
    if(counters.refresh==11){
        if(!overlay(2)){counters.refresh=0;goto bad;}
        detect();
        arg="";
        counters.refresh=2;
        goto reload;
    }
    if(counters.refresh==5||counters.refresh==6){
        u8 make=counters.refresh==6;
        counters.refresh=0;
        strcpy(line,(char*)0x7100);
        execute();
        if(!make)stopTime();
        name=make?"make":"time";arg="";
        counters.refresh=2;
        goto reload;
    }
    if(counters.refresh>=3){
        launch((char*)0x7100,counters.refresh==4?2:0);
        counters.refresh=2;
        goto reload;
    }
    if(counters.refresh==1){
        counters.refresh=2;
        if(background)launch(line,4);
        goto reload;
    }
    counters.refresh=0;
    return 1;
nomem:
    text("RAMWorks required\n");failed=1;return 1;
bad:
    failed=shfail(name,BADEXEC);return 1;
}

/* Appel depuis SH. Ne jamais rendre la main dans le code de Bash après
 * avoir rechargé SH. Le résultat et les tokens sont en Language Card. */
#pragma bss-name(push,"TASKDATA")
BashFrame bash;
#pragma bss-name(push,"SHELLSTATE")
static char functionStore[220];
#pragma bss-name(pop)
#pragma bss-name(pop)
/* Resident pointers survive parser and shell overlay replacements. */
char *bashPath, *bashVersion;
/* Compare only a complete command name. Return its byte length. */
extern u8 __fastcall__ shellName(char *p);
u8 bashParse(void){
    bash.parsing=1;
    bash.error=1;
    if(!extended(bash.mode?bashPath:"/lib/shparse",""))text("bash: unavailable\n");
    bash.parsing=0;
    if(!overlay(1)){flush();for(;;){}}
    return bash.root;
}
#pragma code-name ("DIAG")
#pragma rodata-name ("DIAG")
static void interpret(void){
    char *s=line;
    u8 parent=bash.mode,started=0,n;
    if(!strncmp(s,"/bin/",5))s+=5;
    if(!strncmp(s,"sh",2)&&(!s[2]||s[2]==' ')){
        if(s!=line)memmove(line,s,strlen(s)+1);
        if(!line[2]){
            if(parent){bash.mode=0;bashContext(1);}
            return;
        }
        bash.mode=0;
        if(overlay(1))sh(line);
        bash.mode=parent;
        return;
    }
    n=shellName(s);
    if(n){
        s+=n;
        while(*s==' ')s++;
        if(parent){text("bash: nested shell unavailable\n");return;}
        bashPath=n==10?"/lib/bash205":"/bin/bash";
        bashVersion=n==10?"2.05b-bsd65":"1.14.7-bsd65";
        bash.launching=1;
        if(!extended(bashPath,s))text("bash: unavailable\n");
        bash.launching=0;
        bash.functions=functionStore;memset(functionStore,0,sizeof(functionStore));
        if(!parent&&bash.mode){bashContext(2);started=1;}
        if(bash.mode!=2)return;
        /* L'argument suit déjà le nom. Le lecteur de scripts V7 gère
         * l'anticipation, les paramètres et les blocs multilignes. */
        memmove(line+3,s,strlen(s)+1);memcpy(line,"sh ",3);
    }
    if(overlay(1))sh(line);
    if(bash.mode==2)bash.mode=parent;
    if(!bash.mode&&(parent||started))bashContext(1);
}
