/* V7 nm.c, sélection et tri adaptés aux symboles 65C02 et à ar V7.
 * Voir LICENSE-Caldera.txt. Les objets dépouillés sont signalés. */
#include "archive.h"
typedef struct {u16 value;char type,name[13];} Symbol;
static Symbol sym[80];
static u8 numeric,reverse,unsorted,prefix,undefinedOnly,status;
static char *file;
static char member[15];
static u16 ino;
static void label(void){
    outs(file);putchar(':');
    if(*member){outs(member);putchar(':');}
}
static int compare(Symbol *a,Symbol *b){
    int n=numeric?(a->value>b->value)-(a->value<b->value):0;
    if(!n)n=strcmp(a->name,b->name);
    return reverse?-n:n;
}
static void display(Symbol *s){
    if(prefix)label();
    hex(s->value);putchar(' ');putchar(s->type);putchar(' ');
    puts80(s->name);
}
/* Produce the next 80 sorted symbols on each pass. Equal keys are
 * ordered by their original indices. With -p one scan is enough. */
static u16 ordinal[80];
static Symbol chunk[32];
static void symbols(u32 offset,u32 size){
    u8 tail[6],used,j,haveLast=0;
    u16 n,i,lastId=0;
    Symbol last;
    if(size<6||vol->read(ino,offset+size-6,tail,6)!=6||memcmp(tail,"N65!",4)){
        label();puts80(" no name list");status=1;return;
    }
    n=W(tail+4);
    if(n>4095||size<6UL+n*16){status=1;return;}
    offset+=size-6-n*16;
    do{
        used=0;
        for(i=0;i<n;i++){
            Symbol *s=chunk+(i&31);
            if(!(i&31)){
                u16 bytes=(n-i>32?32:n-i)*16;
                if(vol->read(ino,offset+i*16,chunk,bytes)!=bytes){status=1;return;}
            }
            s->name[12]=0;
            if(undefinedOnly&&s->type!='U')continue;
            if(unsorted){display(s);continue;}
            if(haveLast){
                int c=compare(s,&last);
                if(c<0||(!c&&i<=lastId))continue;
            }
            if(used==80&&compare(s,&sym[79])>=0)continue;
            if(used<80)used++;
            for(j=used-1;j&&compare(&sym[j-1],s)>0;j--){
                sym[j]=sym[j-1];ordinal[j]=ordinal[j-1];
            }
            sym[j]=*s;ordinal[j]=i;
        }
        for(j=0;j<used;j++)display(sym+j);
        if(used==80){last=sym[79];lastId=ordinal[79];haveLast=1;}
    }while(used==80);
}
int program(int argc,char **argv){
    ArHeader h;
    u32 end,at,len;
    u16 magic;
    char *p;
    int i=1;
    while(i<argc&&argv[i][0]=='-'){
        for(p=argv[i++]+1;*p;p++)switch(*p){
            case 'n':numeric=1;break;
            case 'r':reverse=1;break;
            case 'p':unsorted=1;break;
            case 'o':prefix=1;break;
            case 'u':undefinedOnly=1;break;
            case 'g':break;
            default:puts80("usage: nm [-gnopru] [files]");return 2;
        }
    }
    do{
        file=i<argc?argv[i]:"a.out";member[0]=0;
        ino=vol->find(file);
        if(!ino||vol->read(ino,0,&magic,2)!=2){label();puts80(" cannot open");status=1;continue;}
        end=vol->size(ino);
        if(magic!=AR_MAGIC){
            if(!prefix&&argc-i>1){label();putchar(10);}
            symbols(0,end);
        }else for(at=2;at<end;){
            if(vol->read(ino,at,&h,sizeof(h))!=sizeof(h))return 1;
            at+=sizeof(h);len=long7(h.size);
            if(len>end-at)return 1;
            memcpy(member,h.name,14);
            if(EQ(member,"__.SYMDEF")){at+=len+(len&1);continue;}
            if(!safeName(member))return 1;
            if(!prefix){label();putchar(10);}
            symbols(at,len);at+=len+(len&1);
        }
    }while(++i<argc);
    return status;
}
