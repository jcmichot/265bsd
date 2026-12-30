/* Adaptation du parcours doname et des règles de Research Unix V7 make.
 * Sources dans contrib/v7/make, licence Caldera. Le graphe est borné et
 * les commandes sont conservées en AUX pendant les changements d'image. */
#include "lib.h"
#include <setjmp.h>
#define EQ(a,b) (!strcmp(a,b))
#define W(p) (*(u16*)(p))
#define REQUEST ((char*)0x7100)
#define NSLOT 24
typedef struct {
    char *name,*deps;
    u8 first,count,done,dirty;
    u32 modtime;
} Rule;
typedef struct {char *key,*value;} Variable;
static Rule rules[24];
static Variable vars[16];
static char filebuf[2049],*recipes[36],expanded[160],stem[48];
static u8 nr,nv,nc,quiet,force,dry,query,changes;
static u8 block[512];
static jmp_buf abortMake;
static void die(const char *msg){
    outs("make: ");puts80(msg);longjmp(abortMake,1);
}
static char *skip(char *s){while(*s==' '||*s==9)s++;return s;}
static char *token(char **cursor){
    char *s=skip(*cursor),*q=s;
    while(*q&&*q!=' '&&*q!=9)q++;
    if(*q)*q++=0;
    *cursor=q;
    return s;
}
static char *trim(char *p){
    char *q=p+strlen(p);
    while(q>p&&(q[-1]==' '||q[-1]==9||q[-1]==13))*--q=0;
    return skip(p);
}
static char *getvar(char *key){
    u8 i;
    for(i=0;i<nv;i++)if(EQ(key,vars[i].key))return vars[i].value;
    if(EQ(key,"CC"))return "cc";
    if(EQ(key,"AS"))return "as";
    return "";
}
static void variable(char *s,char *eq){
    *eq++=0;
    if(nv==16)die("too many variables");
    vars[nv].key=trim(s);vars[nv++].value=trim(eq);
}
static Rule *lookup(char *s){
    u8 i;
    for(i=0;i<nr;i++)if(EQ(rules[i].name,s))return rules+i;
    return 0;
}
static void parse(char *file){
    char *s=filebuf,*q,*next,*p,*eq;
    u16 ino=vol->find(file),size;
    Rule *r=0;
    if(!ino)return;
    if(vol->size(ino)>2048)die("makefile too big");
    size=vol->size(ino);
    if(vol->read(ino,0,s,size)!=size)die("cannot read makefile");
    while(s&&*s){
        next=strchr(s,10);if(next)*next++=0;
        q=strchr(s,'#');if(q)*q=0;
        p=trim(s);
        if(*p){
            if(p!=s){
                if(!r||nc==36)die("bad recipe");
                recipes[nc++]=p;r->count++;
            }else{
                q=strchr(s,':');eq=strchr(s,'=');
                if(eq&&(!q||eq<q)){variable(s,eq);r=0;}
                else{
                    if(!q||nr==24)die("bad rule");
                    *q++=0;s=trim(s);
                    if(!*s||strpbrk(s," \t")||lookup(s))die("bad target");
                    r=rules+nr++;
                    r->name=s;r->deps=trim(q);r->first=nc;
                    p=strchr(r->deps,59);
                    if(p){
                        *p++=0;
                        if(nc==36)die("too many commands");
                        recipes[nc++]=trim(p);r->count++;
                    }
                }
            }
        }
        s=next;
    }
}
static u32 exists(char *name){
    u16 ino=vol->find(name);
    u8 node[64];
    u32 stamp;
    if(!ino)return 0;
    if(ino<=8192){
        if(!os->getinode(ino,node,0))die("cannot stat");
    }else{
        /* Mounted V7 volumes (including /tmp) encode the mount slot
         * in the inode number. Select the volume before reading its
         * local inode and restore the root superblock even on error. */
        u8 ok;
        if(ino<16384 || ino>=32768u || MKIND[MSERIAL(ino)]!=3)
            die("cannot stat");
        if(!((u8 (*)(u16))0x347a)(ino))die("cannot stat");
        ok=os->getinode(LOCALINO(ino),node,0);
        if(!((u16 (*)(u16))0x3431)(ok))die("cannot stat");
    }
    stamp=((u32)W(node+56)<<16)|W(node+58);
    return stamp?stamp:1;
}
/* Trois lignes de 160 octets par bloc. La première page ($1000 AUX)
 * contient également le nombre de commandes et le prochain indice. */
static void queue(char *s){
    u8 page,slot,n;
    while(*s=='@')s++;
    if(!*s||strlen(s)>149)die("bad command length");
    if(EQ(s,"make")||EQ(s,"/bin/make")||!strncmp(s,"make ",5)||!strncmp(s,"/bin/make ",10))die("recursive make");
    if(dry){puts80(s);return;}
    if(query)return;
    os->aux(1,0,16,block);
    n=block[0];if(n>=NSLOT)die("too many commands");
    block[0]++;
    os->aux(2,0,16,block);
    page=16+2*(n/3);slot=n%3;
    os->aux(1,0,page,block);
    strcpy((char*)block+8+160*slot,s);
    os->aux(2,0,page,block);
}
static void expand(char *s,char *target,char *dep){
    char *v,*p,c,key[2];
    u8 n=0;
    key[1]=0;
    while(*s){
        if(*s!='$'){
            if(n>=149)die("line too long");
            expanded[n++]=*s++;continue;
        }
        c=*++s;if(!c)die("bad variable");
        s++;
        if(c=='@')v=target;
        else if(c=='<')v=dep;
        else if(c=='*')v=stem;
        else if(c=='$')v="$";
        else if(c=='('||c=='{'){
            p=strchr(s,c=='('?')':'}');if(!p)die("bad variable");
            c=*p;*p=0;v=getvar(s);*p=c;s=p+1;
        }else{key[0]=c;v=getvar(key);}
        if(n+strlen(v)>149)die("line too long");
        strcpy(expanded+n,v);n+=strlen(v);
    }
    expanded[n]=0;
}
/* doname V7. Etat 1 pendant la descente, 2 une fois le nœud traité. */
static u32 doname(char *name,u8 depth){
    Rule *r=lookup(name),*child;
    u32 ptime,tdep=0,td;
    char deps[150],*cursor=deps,*first=0,*s;
    u8 i,dirty=0;
    if(depth>7||strlen(name)>44)die("dependency limit");
    if(r&&r->done==1)die("dependency cycle");
    if(r&&r->done==2)return r->modtime;
    ptime=exists(name);
    if(r){
        r->done=1;
        expand(r->deps,name,"");
        strcpy(deps,expanded);
    }else{
        strcpy(deps,name);strcat(deps,".c");
        if(!exists(deps)){
            if(ptime)return ptime;
            outs(name);die(": unknown target");
        }
    }
    while(*(s=token(&cursor))){
        if(!first)first=s;
        td=doname(s,depth+1);
        child=lookup(s);
        if((child&&child->dirty)||td==0xffffffffUL)dirty=1;
        if(td>tdep)tdep=td;
    }
    if(!ptime||force||tdep>ptime||dirty||(tdep==1&&ptime==1)){
        strcpy(stem,name);s=strrchr(stem,'.');if(s)*s=0;
        if(r&&r->count){
            for(i=0;i<r->count;i++){
                s=recipes[r->first+i];
                expand(s,name,first?first:"");
                if(!query&&!dry&&!quiet&&*s!='@')puts80(expanded);
                queue(expanded);
            }
            changes=1;
        }else if(!r){
            expand("$(CC) -o $@ $<",name,first);
            if(!query&&!dry&&!quiet)puts80(expanded);
            queue(expanded);changes=1;
        }
        dirty=1;
    }
    if(r){r->done=2;r->dirty=dirty;r->modtime=ptime;}
    return dirty?0xffffffffUL:ptime;
}
static int dispatch(void){
    u8 n;
    os->aux(1,0,16,block);
    n=block[1];
    if(n>=block[0])return 0;
    block[1]++;
    os->aux(2,0,16,block);
    os->aux(1,0,16+2*(n/3),block);
    strcpy(REQUEST,(char*)block+8+160*(n%3));
    os->monitor->m->refresh=6;
    return 0;
}
int program(int argc,char **argv){
    char *file=0,*p,*eq;
    int i,targets=0;
    if(setjmp(abortMake))return 1;
    if(os->monitor->m->refresh==2){
        if(*os->lastStatus){puts80("make: command failed");return 1;}
        return dispatch();
    }
    if(os->busy())die("job active");
    for(i=1;i<argc;i++){
        p=argv[i];
        if(*p=='-'){
            argv[i]=0;
            if(EQ(p,"-f")){
                if(++i>=argc)die("missing file");
                file=argv[i];argv[i]=0;continue;
            }
            while(*++p)switch(*p){
                case 'n':dry=1;break;
                case 'q':query=1;break;
                case 's':quiet=1;break;
                case 'B':force=1;break;
                default:die("usage: make [-nsqB] [-f file] [name=value] [targets]");
            }
        }else if((eq=strchr(p,'='))!=0){variable(p,eq);argv[i]=0;}
        else targets++;
    }
    if(file&&!vol->find(file))die("cannot open");
    parse(file?file:vol->find("makefile")?"makefile":"Makefile");
    memset(block,0,512);os->aux(2,0,16,block);
    if(!targets){
        if(!nr)die("no target");
        doname(rules[0].name,0);
    }else for(i=1;i<argc;i++)if(argv[i])doname(argv[i],0);
    if(query)return changes;
    if(!changes&&!quiet)puts80("make: up to date");
    return dispatch();
}
