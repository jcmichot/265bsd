/* Génération d'assembleur à partir du frontal C4. Les fonctions partagent
 * les routines de crt65. Les données privées suivent le code du module. */
#include "c4.h"
#include "runtime.h"
#include <ctype.h>
#include <setjmp.h>
#define TEMP "/tmp/.c136.s"
#define ASM ((char*)0x9f00)
#define SYMBOLS ((u16*)0xe100)
static u16 usedAsm,entry;
static u8 targets[512];
static jmp_buf bad;
static void emitText(char *s){
    if(usedAsm+strlen(s)>8320)longjmp(bad,1);
    strcpy(ASM+usedAsm,s);usedAsm+=strlen(s);
}
static void decimal(u16 n){char digits[7];utoa(n,digits,10);emitText(digits);}
static void ident(u16 *s){
    char id[13],*p=(char*)s[2];
    u8 i=0;
    if(s[3]==Fun&&s[5]==entry){emitText("main");return;}
    if((u16)p<0xa00||(u16)p>=0x1000)longjmp(bad,1);
    while(*p=='_'||isalnum(*p)){
        if(i==12)longjmp(bad,1);
        id[i++]=*p++;
    }
    id[i]=0;emitText(id);
}
static void label(u16 pos){
    emitText(".L");decimal((pos-0x7108)/2);
}
static void operand65(u16 n,u8 ref){
    if(ref){
        emitText("lda #<.D+");decimal(n-0x7500);
        emitText("\nldx #>.D+");decimal(n-0x7500);
    }else{
        emitText("lda #");decimal(n&255);
        emitText("\nldx #");decimal(n>>8);
    }
    emitText("\n");
}
static void generate(void){
    u16 *p=(u16*)CODESTART,*limit=(u16*)*(u16*)(HEADER+4),*s,op,v,i;
    u8 ref;
    u16 n=*(u16*)0x75fe;
    if(limit<p||limit>(u16*)0x7500||n>240)longjmp(bad,1);
    entry=*(u16*)(HEADER+6);
    emitText(".c65\n.text\n");
    while(p<limit){
        op=*p++;
        if(op<=ADJ||op==128){
            v=*p++;
            if(op>=JMP&&op<=BNZ&&v>=0x7108&&v<(u16)limit)targets[(v-0x7108)/2]=1;
        }
    }
    p=(u16*)CODESTART;
    while(p<limit){
        if(targets[p-(u16*)CODESTART]){label((u16)p);emitText(":\n");}
        for(s=SYMBOLS;s<SYMBOLS+360&&*s;s+=9){
            if(s[3]==Fun&&s[5]==(u16)p){
                emitText(".globl ");ident(s);emitText("\n");ident(s);emitText(":\n");
            }
        }
        op=*p++;
        /* Les constantes comprises dans la plage des données restent littérales. */
        ref=op==128;
        if(ref)op=IMM;
        v=op<=ADJ?*p++:0;
        /* Replier deux constantes sans traverser une cible de branchement. */
        if(op==IMM&&!ref&&p+4<=limit&&p[0]==PSH&&p[1]==IMM){
            i=p-(u16*)CODESTART;
            if(!targets[i]&&!targets[i+1]&&!targets[i+3]){
                switch(p[3]){
                    case ADD:v+=p[2];p+=4;break;
                    case SUB:v-=p[2];p+=4;break;
                    case MUL:v*=p[2];p+=4;break;
                    case AND:v&=p[2];p+=4;break;
                    case OR:v|=p[2];p+=4;break;
                    case XOR:v^=p[2];p+=4;break;
                }
            }
        }
        if(op>EXIT)longjmp(bad,1);
        if(op>=JMP&&op<=BNZ){
            if(op==BZ||op==BNZ){
                emitText("jsr ");decimal(TRUTH);emitText("\ncmp #0\n");
                emitText(op==BZ?"bne ":"beq ");label((u16)p);emitText("\n");
                targets[p-(u16*)CODESTART]=1;
            }
            if(op==JSR&&v>=0xe100){
                s=(u16*)v;
                if(s>=SYMBOLS+360)longjmp(bad,1);
                emitText(".extern ");ident(s);emitText("\njsr ");ident(s);
            }else{
                emitText(op==JSR?"jsr ":"jmp ");label(v);
            }
        }else{
            if(!fn[op])longjmp(bad,1);
            /* Un retour explicite peut être suivi du retour implicite. */
            if(op==LEV&&p<limit&&*p==LEV&&!targets[p-(u16*)CODESTART])p++;
            if(op<=ADJ||op==PRTF)operand65(op==PRTF?p[1]:v,ref);
            emitText(op==LEV?"jmp ":"jsr ");decimal(fn[op]);
        }
        emitText("\n");
    }
    if(n){
        emitText(".data\n.D:\n");
        for(i=0;i<n;i++){
            emitText(i%16?",":".byte ");decimal((u8)DATASTART[i]);
            if(i%16==15||i+1==n)emitText("\n");
        }
    }
}
int program(int argc,char **argv){
    char cmd[96],*dest;
    if(argc!=2||(*HEADER!='S'&&*HEADER!='c')||setjmp(bad)){
        puts80("cgen: invalid input or assembly limit");return 1;
    }
    generate();
    dest=*HEADER=='S'?argv[1]:TEMP;
    if(vol->find(dest)||!os->save(dest,ASM,usedAsm,0)){puts80("cgen: output exists or write error");return 1;}
    if(*HEADER=='c'){
        strcpy(cmd,"-o ");strcat(cmd,argv[1]);strcat(cmd," -T " TEMP);
        strcpy(os->arguments,cmd);os->command="/bin/as";os->monitor->m->refresh=7;
    }
    return 0;
}
