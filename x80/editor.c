/* Un exécutable pour chaque éditeur. $A000–$BFFF reste réservé au texte. */
#include "abi.h"
#include <stdlib.h>
static Xapi *api;
#define fs (*api->volume)
#ifdef CMD_vi
#define rowBuffer ((u8*)0x72a0)
extern void emptyRow(void);
extern void __fastcall__ showRow(u8 row);
extern char *__fastcall__ textRow(char *p);
#endif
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
    char *scratch="/tmp/.vi-save";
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
#ifdef CMD_vi
static u16 previous(u16 p) {
    p=bol(p);return p?bol(p-1):0;
}
#endif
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
#ifdef CMD_vi
static void paint(u8 i,const char *s) {
    while(*s && i<80)rowBuffer[i++]=*s++|128;
}
static void draw(void) {
    u16 start=bol(cur),row=0,p,col=cur-start,left=col/80*80;
    u8 i;
    if(top>start || top>len) top=start;
    p=top;
    while(p<start) {row++;p=next(p);}
    while(row>=23) {top=next(top);row--;}
    p=top;
    for(i=0;i<23;i++){
        emptyRow();
        if(p>len)rowBuffer[0]=0xfe;
        else {
            if(i==row)p+=left;
            p=textRow(DATA+p)-DATA;
        }
        if(i==row){
            /* Espace inverse : pavé plein. DATA reste inchangé. */
            rowBuffer[col-left]=0x20;
        }
        showRow(i);
    }
    emptyRow();
    paint(0,insert?"-- INSERT --":filename);
    if(dirty)paint(28,"[+]");
    if(msg)paint(34,msg);
    showRow(23);
    msg=0;
}
static void ask(u8 prefix) {
    u8 n=0,c;
    for(;;) {
        emptyRow();
        rowBuffer[0]=prefix|128;
        prompt[n]=0;
        paint(1,prompt);
        rowBuffer[1+n]=0x20;
        showRow(23);
        c=editorKey();
        if(c==13) return;
        if(c==27) {prompt[0]=0;return;}
        if(c==8||c==127) {if(n)n--;}
        else if(c>=32&&n<77) prompt[n++]=c;
    }
}
#endif
static u8 save(void) {
    if(len && DATA[len-1]!=10) {
        if(len==MAXTEXT) {msg="BUFFER FULL";return 0;}
        DATA[len++]=10;DATA[len]=0;
    }
    if(!editSave(filename,DATA,len)) {msg="WRITE FAILED";return 0;}
    dirty=0;msg="WRITTEN";return 1;
}
#ifdef CMD_vi
static void find(void) {
    char *p;
    if(!pattern[0]) return;
    p=strstr(DATA+cur+(cur<len),pattern);
    if(!p) p=strstr(DATA,pattern);
    if(p) cur=p-DATA;
    else msg="NOT FOUND";
}
static void vertical(u8 up) {
    u16 col=cur-bol(cur),p=up?previous(cur):next(cur),end;
    if((!up&&p>=len)||(up&&!bol(cur))) return;
    end=endline(p);
    cur=p+col<end?p+col:end;
}
/* :s/ancien/nouveau/ ou :%s/ancien/nouveau/g, texte littéral.
 * Le tampon original est restauré si le résultat dépasse la capacité. */
static void substitute(void) {
    u8 all=prompt[0]=='%',global;
    char *a=prompt+all+2,*b=strchr(a,'/'),*flags,*hit;
    u16 pos=all?0:bol(cur),end,m,n;
    if(!b||a==b)goto bad;
    *b++=0;
    flags=strchr(b,'/');
    if(!flags)goto bad;
    *flags++=0;
    if(*flags&&strcmp(flags,"g"))goto bad;
    global=*flags;
    m=strlen(a);n=strlen(b);
    end=all?len:endline(pos);
    hit=strstr(DATA+pos,a);
    if(!hit||hit-DATA>=end) {msg="NOT FOUND";return;}
    snapshot();
    do {
        pos=hit-DATA;
        if(len-m+n>MAXTEXT) {undo();msg="BUFFER FULL";return;}
        erase(pos,m);add(b,n);
        end=end-m+n;
        pos=cur;
        if(!global)pos=next(pos);
        hit=strstr(DATA+pos,a);
    } while(hit&&hit-DATA<end);
    top=bol(cur);
    return;
bad:msg="BAD SUBSTITUTE";
}
static void visual(void) {
    u8 c;
    u16 n,p;
    for(;;) {
        draw();c=editorKey();
        if(insert) {
            if(c==27||c==3) {insert=0;if(cur && DATA[cur-1]!=10) cur--;}
            else if(c==8||c==127) {if(cur) erase(cur-1,1);}
            else if(c==13||c==9||c>=32) {
                if(c==13)c=10;
                add((char*)&c,1);
            }
            continue;
        }
        switch(c) {
        case 'h':case 8: if(cur>bol(cur))cur--;break;
        case 'l':case 21: if(cur<endline(cur))cur++;break;
        case 'j':case 10:vertical(0);break;
        case 'k':case 11:vertical(1);break;
        case '0':cur=bol(cur);break;
        case '$':p=endline(cur);cur=p>bol(cur)?p-1:p;break;
        case 'G':cur=bol(len?len-1:0);break;
        case 'g':if(editorKey()=='g')cur=0;break;
        case 'w':
            while(cur<len&&DATA[cur]>32)cur++;
            while(cur<len&&DATA[cur]<=32)cur++;
            break;
        case 'b':
            while(cur&&DATA[cur-1]<=32)cur--;
            while(cur&&DATA[cur-1]>32)cur--;
            break;
        case 'i':case 'a':case 'A':case 'I':case 'o':case 'O':
            snapshot();
            if(c=='a'&&cur<endline(cur))cur++;
            if(c=='A')cur=endline(cur);
            if(c=='I')cur=bol(cur);
            if(c=='o'||c=='O') {
                cur=c=='o'?endline(cur):bol(cur);
                n=len;add("\n",1);
                if(c=='O'&&len>n)cur--;
            }
            insert=1;break;
        case 3:insert=0;msg="INTERRUPT";break;
        case 'J':p=endline(cur);if(p+1<len){snapshot();DATA[p]=' ';cur=p;dirty=1;}break;
        case 'r':c=editorKey();if(c>=32&&cur<len){snapshot();DATA[cur]=c;dirty=1;}break;
        case 'D':case 'C':snapshot();erase(cur,endline(cur)-cur);insert=c=='C';break;
        case 'x':snapshot();erase(cur,1);break;
        case 'y':case 'd':
            if(editorKey()!=c) break;
            p=bol(cur);n=next(cur)-p;
            if(n>=sizeof(yank)) {msg="LINE TOO LONG";break;}
            memcpy(yank,DATA+p,n);yank[n]=0;
            if(c=='d') {snapshot();erase(p,n);}
            break;
        case 'p':snapshot();cur=next(cur);p=cur;add(yank,strlen(yank));cur=p;break;
        case 'u':undo();break;
        case '/':ask('/');if(strlen(prompt)<sizeof(pattern))strcpy(pattern,prompt);
            find();break;
        case 'n':find();break;
        case 'Z':if(editorKey()=='Z'&&save()) return;break;
        case ':':
            ask(':');
            if(!strncmp(prompt,"s/",2)||!strncmp(prompt,"%s/",3))substitute();
            else if(!strcmp(prompt,"w"))save();
            else if(!strncmp(prompt,"w ",2)&&prompt[2]) {
                if(fs->find(prompt+2))msg="FILE EXISTS";
                else msg=storefile(prompt+2,DATA,len,0)?"COPIED":"WRITE FAILED";
            }
            else if(!strcmp(prompt,"wq")||!strcmp(prompt,"x")) {if(save())return;}
            else if(!strcmp(prompt,"q!")) return;
            else if(!strcmp(prompt,"q")) {if(!dirty)return;msg="USE :q! TO DISCARD";}
            else if(*prompt>='1'&&*prompt<='9')cur=nth(atoi(prompt));
            else msg="UNKNOWN COMMAND";
            break;
        }
        if(cur>len)cur=len;
        if(top>len || (top&&DATA[top-1]!=10))top=0;
    }
}
#endif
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
        if(c=='Q'||(c=='q'&&!dirty))return;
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
    #ifdef CMD_vi
        visual();
        emptyRow();
        for(block=0;block<24;block++)showRow(block);
        *api->cursor=0;
        text("VI EXIT\n");
#else
    ed();
#endif
    return 0;
}
