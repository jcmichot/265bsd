/* Full-screen editor. A 32-bit position represents EOF at exactly 64 KiB. */
#include "abi.h"
#include <stdlib.h>
static Xapi *api;
#define fs (*api->volume)
#define COLS (*(volatile u8*)0xe063)
#define LINES (*(volatile u8*)0xe064)
#define rowBuffer ((u8*)0x7240)
extern void emptyRow(void);
extern void __fastcall__ showRow(u8 row);
#define prompt (*(char(*)[96])0x7100)
#define pattern (*(char(*)[60])0x7160)
#define yank (*(char(*)[160])0x71a0)
static u32 cur,len,top,oldlen,oldcur;
static u8 dirty,insert,canundo,newfile;
static char *filename;
static const char *msg;
#include "vipages.h"

static u32 bol(u32 p){
    u16 at,n;
    char *s;
    while(p){
        at=physicalOffset(p-1);
        n=(at&511)+1;
        if(p>gap && p-gap<n)n=p-gap;
        s=pointer(at,0);
        while(n--){if(*s--==10)return p;p--;}
    }
    return 0;
}
static u32 endline(u32 p){
    char *s,*hit;
    u16 n;
    while(p<len){
        n=span(p);s=pointer(physicalOffset(p),0);
        hit=memchr(s,10,n);
        if(hit)return p+(hit-s);
        p+=n;
    }
    return p;
}
static u32 next(u32 p){p=endline(p);return p<len?p+1:p;}
static u32 previous(u32 p){p=bol(p);return p?bol(p-1):0;}
static u32 nth(u16 n){
    u32 p=0;
    while(n>1&&p<len){p=next(p);n--;}
    return p;
}
static u8 streamFile(u16 ino){
    u32 p=0;
    u16 n;
    while(p<len){
        n=len-p>512?512:(u16)(len-p);
        readText(p,STAGE,n);
        if(fault||fs->write(ino,p,STAGE,n)!=n)return 0;
        p+=n;
    }
    return 1;
}
/* Stage a complete replacement on the same root storage class. Keep
 * the original inode so hard links still see the edited file. */
static u8 saveAs(char *name){
    u16 original=fs->find(name),tmp;
    u8 before[64],after[64],old[43];
    char *scratch;
    if(fault)return 0;
    if(!original){
        tmp=fs->create(name,0);
        if(!tmp)return 0;
        if(streamFile(tmp))return 1;
        fs->unlink(name,0);
        return 0;
    }
    if(original>8192){
        if(!fs->truncate(original))return 0;
        return streamFile(original);
    }
    if(!api->getinode(original,before,0)||!(*(u16*)before&0200))return 0;
    scratch=before[51]==2?"/ram/.vi-save":before[51]?"/tmp/.vi-save":"/.vi-save";
    if(fs->find(scratch))return 0;
    tmp=fs->create(scratch,0);
    if(!tmp)return 0;
    if(!streamFile(tmp)||!api->getinode(tmp,after,0)){
        fs->unlink(scratch,0);return 0;
    }
    memcpy(old,before+8,43);
    memcpy(before+8,after+8,43);
    memcpy(after+8,old,43);
    if(!api->getinode(original,before,1)||!api->getinode(tmp,after,1))return 0;
    return fs->unlink(scratch,0);
}
static u8 save(void){
    u16 target=fs->find(filename);
    if(target&&!(fs->mode(target)&0200)){msg="READ ONLY";return 0;}
    if(newfile&&len&&len<LIMIT&&get(len-1)!=10){cur=len;add("\n",1);}
    if(!saveAs(filename)){msg="WRITE FAILED";return 0;}
    dirty=0;wasDirty=1;msg="WRITTEN";return 1;
}
#include "re/request.h"
static u32 search(u32 p,char *word){
    u16 n=strlen(word),k;
    char *s,*hit;
    u8 result;
    u32 e;
    /* Literal searches retain the fast paged path, even on long lines. */
    if(strpbrk(word,"^$.*[\\\\")){
        request->patternText=word;
        request->subject=STAGE;
        while(p<len){
            e=endline(p);
            if(e-p>511){msg="RE LINE TOO LONG";return len;}
            readText(p,STAGE,e-p);
            STAGE[(u16)(e-p)]=0;
            request->continuation=p&&get(p-1)!=10;
            result=rx();
            if(result==2){msg="RE ERROR";return len;}
            if(result)return p+request->start;
            p=e+1;
        }
        return len;
    }
    request->length=n;
    while(p+n<=len){
        k=span(p);s=pointer(physicalOffset(p),0);
        hit=memchr(s,*word,k);
        if(!hit){p+=k;continue;}
        p+=hit-s;
        if(p+n>len)break;
        readText(p,STAGE,n);
        if(!memcmp(STAGE,word,n))return p;
        p++;
    }
    return len;
}
static void find(void){
    u32 p;
    if(!*pattern)return;
    p=search(cur+(cur<len),pattern);
    if(p==len&&!msg)p=search(0,pattern);
    if(p<len)cur=p;else if(!msg)msg="NOT FOUND";
}
static u8 editorKey(void){
    const Monitor *m=api->monitor;
    while(*m->bg && !(REG(0xc000)&128) && !*m->tty &&
          !*api->destination && !*api->capture && !*api->input){
        api->yieldCPU();
        if(*api->lastStatus)break;
    }
    return api->getkey();
}
static void paint(u8 i,const char *s) {
    while(*s && i<COLS)rowBuffer[i++]=*s++|128;
}

static void draw(void){
    u32 start=bol(cur),p,col=cur-start,left=col/COLS*COLS,end;
    u8 row=0,i,j,n;
    /* Bound the walk after G or a distant search to one screen. */
    if(top>start)top=start;
    p=start;
    while(p>top && row<LINES-2){p=previous(p);row++;}
    top=p;
    for(i=0;i<LINES-1;i++){
        emptyRow();
        if(p>len)rowBuffer[0]=0xfe;
        else{
            if(i==row)p+=left;
            end=endline(p);
            n=end-p>COLS?COLS:(u8)(end-p);
            readText(p,(char*)rowBuffer,n);
            for(j=0;j<n;j++)rowBuffer[j]=rowBuffer[j]==9?0xa0:rowBuffer[j]|128;
            p=end+1;
        }
        if(i==row)rowBuffer[(u8)(col-left)]=0x20;
        showRow(i);
    }
    emptyRow();
    paint(0,insert?"-- INSERT --":filename);
    if(dirty)paint(28,"[+]");
    if(msg)paint(34,msg);
    showRow(LINES-1);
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
        showRow(LINES-1);
        c=editorKey();
        if(c==13) return;
        if(c==27) {prompt[0]=0;return;}
        if(c==8||c==127) {if(n)n--;}
        else if(c>=32&&n<94&&n<COLS-2) prompt[n++]=c;
    }
}
static void vertical(u8 up) {
    u32 col=cur-bol(cur),p=up?previous(cur):next(cur),end;
    if((!up&&p>=len)||(up&&!bol(cur))) return;
    end=endline(p);
    cur=p+col<end?p+col:end;
}
/* :s/ancien/nouveau/ ou :%s/ancien/nouveau/g, texte littéral.
 * Le tampon original est restauré si le résultat dépasse la capacité. */
static void substitute(void) {
    u8 all=prompt[0]=='%',global;
    char *a=prompt+all+2,*b=strchr(a,'/'),*flags;
    u32 pos=all?0:bol(cur),end,hit;
    u16 m,n;
    if(!b||a==b)goto bad;
    *b++=0;
    flags=strchr(b,'/');
    if(!flags)goto bad;
    *flags++=0;
    if(*flags&&strcmp(flags,"g"))goto bad;
    global=*flags;
    n=strlen(b);
    end=all?len:endline(pos);
    hit=search(pos,a);
    if(hit>=end) {if(!msg)msg="NOT FOUND";return;}
    snapshot();
    do {
        pos=hit;m=request->length;
        if(len-m+n>LIMIT) {undo();msg="BUFFER FULL";return;}
        erase(pos,m);add(b,n);
        end=end-m+n;
        pos=cur;
        if(!global)pos=next(pos);else if(!m)pos++;
        hit=search(pos,a);
    } while(hit<end);
    top=bol(cur);
    return;
bad:msg="BAD SUBSTITUTE";
}
static void visual(void) {
    u8 c;
    u32 n,p;
    for(;;) {
        draw();if(fault)return;c=editorKey();
        if(insert) {
            if(c==27||c==3) {insert=0;if(cur && get(cur-1)!=10) cur--;}
            else if(c==8||c==127) {if(cur) erase(cur-1,1);}
            else if(c==13||c==9||c>=32) {
                if(c==13)c=10;
                add((char*)&c,1);
            }
            continue;
        }
        switch(c) {
        case 'h':case 8: if(cur>bol(cur))cur--;break;
        case 'l':case ' ':case 21: if(cur<endline(cur))cur++;break;
        case 'j':case 10:vertical(0);break;
        case 'k':case 11:vertical(1);break;
        case '0':cur=bol(cur);break;
        case '$':p=endline(cur);cur=p>bol(cur)?p-1:p;break;
        case 'G':cur=bol(len?len-1:0);break;
        case 'g':if(editorKey()=='g')cur=0;break;
        case 'w':
            while(cur<len&&get(cur)>32)cur++;
            while(cur<len&&get(cur)<=32)cur++;
            break;
        case 'b':
            while(cur&&get(cur-1)<=32)cur--;
            while(cur&&get(cur-1)>32)cur--;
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
        case 'J':p=endline(cur);if(p+1<len){snapshot();change(p,' ');cur=p;dirty=1;}break;
        case 'r':c=editorKey();if(c>=32&&cur<len){snapshot();change(cur,c);dirty=1;}break;
        case 'D':case 'C':snapshot();erase(cur,endline(cur)-cur);insert=c=='C';break;
        case 'x':snapshot();erase(cur,1);break;
        case 'y':case 'd':
            if(editorKey()!=c) break;
            p=bol(cur);n=next(cur)-p;
            if(n>=sizeof(yank)) {msg="LINE TOO LONG";break;}
            readText(p,yank,n);yank[n]=0;
            if(c=='d') {snapshot();erase(p,n);}
            break;
        case 'p':snapshot();cur=next(cur);p=cur;add(yank,strlen(yank));cur=p;break;
        case 'u':undo();break;
        case '/':ask('/');
            c=strlen(prompt);
            if(c&&prompt[c-1]=='/')prompt[--c]=0;
            if(c&&c<sizeof(pattern))strcpy(pattern,prompt);
            find();break;
        case 'n':find();break;
        case 'Z':if(editorKey()=='Z'&&save()) return;break;
        case ':':
            ask(':');
            if(!strncmp(prompt,"s/",2)||!strncmp(prompt,"%s/",3))substitute();
            else if(!strcmp(prompt,"w"))save();
            else if(!strncmp(prompt,"w ",2)&&prompt[2]) {
                if(fs->find(prompt+2))msg="FILE EXISTS";
                else msg=saveAs(prompt+2)?"COPIED":"WRITE FAILED";
            }
            else if(!strcmp(prompt,"wq")||!strcmp(prompt,"x")) {if(save())return;}
            else if(!strcmp(prompt,"q!")) return;
            else if(!strcmp(prompt,"q")) {if(!dirty)return;msg="USE :q! TO DISCARD";}
            else if(*prompt>='1'&&*prompt<='9')cur=nth(atoi(prompt));
            else msg="UNKNOWN COMMAND";
            break;
        }
        if(cur>len)cur=len;
        if(top>len)top=0;
    }
}
extern u8 _BSS_RUN__,_BSS_SIZE__;
u8 entry(Xapi *interface){
    u16 ino,n;
    u8 i;
    char *data;
    memset(&_BSS_RUN__,0,(u16)&_BSS_SIZE__);
    api=interface;
    filename=api->arguments;
    ino=fs->find(filename);
    newfile=!ino;
    if(ino&&!(fs->mode(ino)&0200))msg="READ ONLY";
    if(!*filename||(ino&&(fs->mode(ino)&DIR))){api->print("BAD NAME\n");return 1;}
    len=ino?fs->size(ino):0;
    if(len>LIMIT){api->print("FILE TOO LARGE\n");return 1;}
    if(!reservePages()){api->print("NO EXTENDED MEMORY\n");return 1;}
    while(gap<len){
        n=len-gap>512?512:(u16)(len-gap);
        data=page(gap>>9,1);
        if(fault||fs->read(ino,gap,data,n)!=n){msg="READ FAILED\n";goto failed;}
        if(memchr(data,0,n)){msg="BINARY FILE\n";goto failed;}
        gap+=n;
    }
    pattern[0]=yank[0]=0;
    visual();
    emptyRow();
    for(i=0;i<LINES;i++)showRow(i);
    if(*api->monitor->tty)api->put(12);else *api->cursor=0;
    if(fault){msg="VI BACKING I/O ERROR\n";goto failed;}
    releasePages();
    api->print("VI EXIT\n");
    return 0;
failed:
    releasePages();api->print(msg);return 1;
}
