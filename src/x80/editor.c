/* Line editor (ed). The full-screen editor now lives in vi.c. */
#include "abi.h"
#include <stdlib.h>
static Xapi *api;
#define fs (*api->volume)

#define flush() api->refresh()
/* Ne pas monopoliser le processeur en attendant une touche. */
static u8 editorKey(void){
    const Monitor *m=api->monitor;
    while(*m->bg && !(REG(0xc000)&128) && !*m->tty &&
          !*api->destination && !*api->capture && !*api->input){
        api->yieldCPU();
        if(*api->lastStatus)break;
    }
    return api->getkey();
}
#define text(s) api->print(s)
#define emit(c) api->put(c)
#define number(n) api->decimal(n)
#define io api->block
#define auxblock api->aux

#define storefile api->save
#define swapStart (*api->swapBase)
#define borrowed (*api->loan)
#define groupPresent() api->busy()
#define DATA ((char*)0xa000u)
#define MAXTEXT 8191

static u16 cur,len,top,oldlen,oldcur;
static u8 dirty,insert,canundo;
/* Espace de travail a.out partage uniquement entre commandes successives. */
#define prompt (*(char(*)[96])0x7100)
#define pattern (*(char(*)[60])0x7160)
#define yank (*(char(*)[160])0x71a0)
#define inode api->getinode
#define MODE(p) (*(u16*)(p))
#define LAST 8192
/* Écrire une nouvelle version avant de modifier le fichier existant.
 * Échanger les adresses de blocs conserve l'inode et ses liens physiques.
 * En cas d'échec du second commit, ne jamais libérer de blocs partagés. */
extern u8 _SAVE_LOAD__,_SAVE_SIZE__,_SAVE_RUN__;
#pragma code-name(push,"SAVE")
u8 editSave(char *name,void *data,u16 length) {
    u16 original=fs->find(name),tmp;
    u8 before[64],after[64],old[44];
    /* Only root inodes use the block exchange below. The temporary
     * inode must be on the same V7 volume even when /tmp is in RAM. */
    char *scratch="/.ed-save";
    if(!original||original>LAST)return storefile(name,data,length,0)!=0;
    if(!inode(original,before,0)||!(MODE(before)&0200)||fs->find(scratch))return 0;
    tmp=storefile(scratch,data,length,0);
    if(!tmp||!inode(tmp,after,0))return 0;
    memcpy(old,before+8,44);
    memcpy(before+8,after+8,44);
    memcpy(after+8,old,44);
    if(!inode(original,before,1)||!inode(tmp,after,1))return 0;
    return fs->unlink(scratch,0);
}

#pragma code-name(pop)
static char *filename;
static const char *msg;

static u16 bol(u16 p) {
    while(p && DATA[p-1]!=10) p--;
    return p;
}
static u16 endline(u16 p) {
    while(p<len&&DATA[p]!=10) p++;
    return p;
}
static u16 next(u16 p) {
    p=endline(p);return p<len?p+1:p;
}

#ifdef CMD_ed
static u16 lineno(u16 p) {
    u16 i,n=1;
    for(i=0;i<p;i++) if(DATA[i]==10) n++;
    return n;
}
#endif
static u16 nth(u16 n) {
    u16 i=0;
    while(n>1&&i<len) {i=next(i);n--;}
    return i;
}
/* Les 8 Kio en haut de la banque auxiliaire 0 sont indépendants
 * du cache V7, de /ram et des tâches RAMWorks. */
static void backup(u8 op) {
    u16 offset;
    for(offset=0;offset<=oldlen;offset+=512)
        if(*api->banks>1)
            auxblock(op,api->monitor->bankmap[1],0x20+(offset>>8),DATA+offset);
        else auxblock(op,0,0xa0+(offset>>8),DATA+offset);
}
static void snapshot(void) {
    oldcur=cur;oldlen=len;backup(2);canundo=1;
}
static void undo(void) {
    if(!canundo) return;
    cur=oldcur;len=oldlen;backup(1);dirty=1;canundo=0;
}
static void erase(u16 p,u16 n) {
    if(!n||p>len||n>len-p) return;
    memmove(DATA+p,DATA+p+n,len-p-n+1);
    len-=n;cur=p;dirty=1;
}
static void add(char *s,u16 n) {
    if(len+n>MAXTEXT) {msg="BUFFER FULL";return;}
    memmove(DATA+cur+n,DATA+cur,len-cur+1);
    memcpy(DATA+cur,s,n);
    len+=n;cur+=n;dirty=1;
}

static u8 save(void) {
    if(len && DATA[len-1]!=10) {
        if(len==MAXTEXT) {msg="BUFFER FULL";return 0;}
        DATA[len++]=10;DATA[len]=0;
    }
    if(!editSave(filename,DATA,len)) {msg="WRITE FAILED";return 0;}
    dirty=0;msg="WRITTEN";return 1;
}

#ifdef CMD_ed
static u8 edline(void) {
    u8 c,n=0;
    for(;;) {
        flush();c=editorKey();
        if(c==13) {emit(10);prompt[n]=0;return n;}
        if(c==8||c==127) {if(n){n--;emit(8);}}
        else if(c>=32&&n<90) {prompt[n++]=c;emit(c);}
    }
}
static u16 addr(char **s,u16 def) {
    u16 n;
    if(**s=='$') {(*s)++;return bol(len?len-1:0);}
    if(**s=='.') {(*s)++;return bol(cur);}
    if(**s<'0'||**s>'9') return def;
    n=atoi(*s);
    while(**s>='0'&&**s<='9') (*s)++;
    return nth(n);
}
#include "re/request.h"
/* Search each line without exposing a newline or the next line to $. */
static u8 lineMatch(u16 a,char *pat){
    u16 e=next(a);
    char saved;
    u8 result;
    if(e>a&&DATA[e-1]==10)e--;
    saved=DATA[e];DATA[e]=0;
    request->patternText=pat;
    request->subject=DATA+a;
    request->continuation=0;
    result=rx();
    DATA[e]=saved;
    return result;
}
static u8 editRE(u16 a,char *s){
    u16 first,n;
    u8 result;
    u8 searching=*s=='/';
    char *end,*rep;
    if(!searching)s++;
    end=strchr(s+1,'/');
    if(searching){
        if(end)*end=0;
        a=next(bol(cur));
        if(a>=len)a=0;
        first=a;
        do{
            if(a>=len)a=0;
            result=lineMatch(a,s+1);
            if(result==2)return 0;
            if(result){
                cur=a;n=next(a);
                while(a<n)emit(DATA[a++]);
                return 1;
            }
            a=next(a);
            if(a>=len)a=0;
        }while(a!=first);
        return 0;
    }
    if(!end)return 0;
    *end=0;rep=end+1;
    end=strchr(rep,'/');
    if(!end||end[1])return 0;
    *end=0;
    if(lineMatch(a,s+1)!=1)return 0;
    n=strlen(rep);
    if(len-request->length+n>MAXTEXT)return 0;
    snapshot();cur=a+request->start;
    erase(cur,request->length);add(rep,n);cur=a;
    return 1;
}
static void ed(void) {
    u16 a,b,n;
    char *s,c;
    cur=bol(len?len-1:0);number(len);emit(10);
    for(;;) {
        edline();s=prompt;
        a=addr(&s,bol(cur));b=a;
        if(*s==',') {s++;b=addr(&s,bol(len?len-1:0));}
        c=*s;
        if(a>b) {text("?\n");continue;}
        if(c=='/'||(c=='s'&&s[1]=='/')){
            if(!editRE(a,s))text("?\n");
            continue;
        }
        if(c=='Q' ||(c=='q'&&!dirty))return;
        if(c=='w'&&save()) {number(len);emit(10);continue;}
        if(c=='u') {undo();continue;}
        if(c=='=') {number(lineno(b));emit(10);continue;}
        if(c=='p'||c=='n') {
            n=next(b);cur=b;
            while(a<n) {
                if(c=='n'&&a==bol(a)) {number(lineno(a));emit(' ');}
                emit(DATA[a++]);
            }
        } else if(c=='a'||c=='i'||c=='c'||c=='d') {
            snapshot();cur=c=='a'?next(b):a;
            if(c=='c'||c=='d')erase(a,next(b)-a);
            if(c!='d') {
                for(;;) {
                    n=edline();if(!strcmp(prompt,"."))break;
                    if(len+n+1>MAXTEXT) {text("? FULL\n");break;}
                    prompt[n]=10;add(prompt,n+1);
                }
                cur=bol(cur?cur-1:0);
            }
        } else text("?\n");
    }
}
#endif
u8 entry(Xapi *interface) {
    char *name;
    u8 block;
    u16 ino;
    memset((void*)0x7240,0,192);
    api=interface;
    /* Le texte remplace la copie initiale du code de sauvegarde. */
    memcpy(&_SAVE_RUN__,&_SAVE_LOAD__,(u16)&_SAVE_SIZE__);

    name=api->arguments;
    ino=fs->find(name);
    if(!*name||(ino&&(fs->mode(ino)&DIR))) {text("BAD NAME\n");return 1;}
    if(ino && fs->size(ino)>MAXTEXT) {text("FILE TOO LARGE\n");return 1;}
    /* Une tâche suspendue ne doit pas perdre sa pile lors du premier u. */
    if(*api->banks==1&&borrowed==1&&groupPresent()){
        for(block=0;block<16;block++){
            auxblock(1,0,0xa0+2*block,DATA);
            if(!io(2,swapStart+16+block,DATA)){return 1;}
        }
    }
    if(*api->banks==1)borrowed=2; /* protéger le tampon undo pendant les passes */
    len=ino?fs->size(ino):0;
    if(len>MAXTEXT || (len && fs->read(ino,0,DATA,len)!=len)) {text("FILE TOO LARGE\n");return 1;}
    filename=name;DATA[len]=0;
    if(strlen(DATA)!=len) {text("BINARY FILE\n"); return 1;}
    cur=top=dirty=insert=canundo=0;msg=0;pattern[0]=yank[0]=0;

    ed();

    return 0;
}
