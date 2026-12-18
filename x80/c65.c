/* Deux passes sur la représentation intermédiaire du frontal C4.
 * Le programme émis contient des JSR, JMP et RTS 65C02 et la bibliothèque
 * statique crt65. Aucun décodage de bytecode pendant son exécution. */
#include "c4.h"
#include "runtime.h"
#include "replace.h"
#define STAGE "/tmp/.cc-new"
#define OLD "/tmp/.cc-old"
#define WORD(p) (*(u16*)(p))
#define BUFFER ((u8*)0xa000)
#define ORIGIN 0x9800u
static u16 address[512],pc,entry,limit;
static u8 *codeptr;
static void byte(u8 b){*codeptr++=b;}
static void word(u16 n){byte(n);byte(n>>8);}
static void call(u16 addr){byte(0x20);word(addr);}
static u16 target(u16 value){
    if(value<0x7108||value>=limit||(value&1))return 0;
    return address[(value-0x7108)/2];
}
static u8 generate(u8 pass){
    u16 *p=(u16*)CODESTART,op,arg,to;
    codeptr=BUFFER;
    while((u16)p<limit){
        pc=ORIGIN+(codeptr-BUFFER);
        if(!pass)address[p-(u16*)CODESTART]=pc;
        op=*p++;
        if(op>EXIT)return 0;
        arg=op<=ADJ?*p++:0;
        if(op>=JMP&&op<=BNZ){
            to=target(arg);
            if(pass&&!to)return 0;
            if(op==BZ||op==BNZ){
                call(TRUTH);
                byte(0xc9);byte(0);             /* CMP #0 */
                byte(op==BZ?0xd0:0xf0);byte(3);
            }
            byte(op==JSR?0x20:0x4c);word(to);
        }else{
            if(!fn[op])return 0;
            if(op<=ADJ||op==PRTF){
                if(op==PRTF)arg=p[1];
                byte(0xa9);byte(arg);          /* argument cc65 dans A/X */
                byte(0xa2);byte(arg>>8);
            }
            /* Le RTS de rtLEV retourne directement à l'appelant. */
            if(op==LEV){byte(0x4c);word(fn[op]);}
            else call(fn[op]);
        }
    }
    return (u16)p==limit;
}
/* Entrées nm de 16 octets, puis signature N65! et compteur. */
static void symbols(void){
    u16 *s=(u16*)0xe100,value;
    u8 i,j,count=0;
    char *name;
    for(i=0;i<40&&s[0];i++,s+=9){
        if(s[3]!=Fun&&s[3]!=Glo)continue;
        value=s[5];
        name=value==entry?"main":(char*)s[2];
        if(value!=entry&&((u16)name<0xa00||(u16)name>=0x1000))continue;
        word(s[3]==Fun?target(value):value);
        byte(s[3]==Fun?'T':'D');
        for(j=0;j<12;j++){
            char c=*name;
            if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'||(c>='0'&&c<='9')){
                byte(c);name++;
            }else break;
        }
        while(j++<13)byte(0);
        count++;
    }
    memcpy(codeptr,"N65!",4);codeptr+=4;word(count);
}
int program(int argc,char **argv){
    u16 ino,n,crt;
    char *dest;
    u16 old;
    if(argc!=2)return 1;
    if(!memcmp(HEADER,"BGEN",4)){
        Exec h;
        n=WORD(HEADER+4);
        if(n<10||n>1280||vol->find(argv[1]))return 1;
        memset(&h,0,16);h.magic=OMAGIC;h.entry=0x8000;h.codeSize=n;h.flags=A_CALL|A_VM;
        ino=os->save(argv[1],&h,16,0);
        if(!ino)return 1;
        if(vol->write(ino,16,HEADER,n)==n&&os->chmodx(ino))return 0;
        vol->unlink(argv[1],0);return 1;
    }
    if(memcmp(HEADER,"NGEN",4))return 1;
    dest=argv[1];old=vol->find(dest);
    if(old){
        u32 len=vol->size(old);
        /* Ne reconstruire que les images natives de cette chaîne. */
        if(len<6144||vol->read(old,len-6,BUFFER,4)!=4||memcmp(BUFFER,"N65!",4)||
           vol->find(STAGE)||vol->find(OLD)){
            puts80("cc: output exists");return 1;
        }
        dest=STAGE;
    }
    limit=WORD(HEADER+4);entry=WORD(HEADER+6);
    HEADER[0]=0;
    if(limit>0x7500||limit<=0x7108||!generate(0)||!target(entry))goto bad;
    crt=vol->find("/lib/crt65");
    if(!crt||vol->read(crt,0,BUFFER,0x16fe)!=0x16fe)goto bad;
    WORD(BUFFER+0x16fe)=target(entry);
    memcpy(BUFFER+0x1700,DATASTART,256);
    ino=os->save(dest,BUFFER,16,0);
    if(ino&&vol->write(ino,16,BUFFER,6144)!=6144){vol->unlink(dest,0);goto bad;}
    if(!ino)goto bad;
    if(generate(1)){
        Exec h;
        memset(&h,0,16);h.magic=OMAGIC;h.flags=A_CALL;h.entry=0x8000;
        h.codeSize=6144+(codeptr-BUFFER);
        symbols();
        h.syms=6144+(codeptr-BUFFER)-h.codeSize;
        n=codeptr-BUFFER;
        if(vol->write(ino,6160,BUFFER,n)==n&&vol->write(ino,0,&h,16)==16&&os->chmodx(ino)){
            if(!old||publish(STAGE,argv[1],OLD))return 0;
        }
    }
    vol->unlink(dest,0);
bad:
    puts80("cc: native code generation failed");return 1;
}
