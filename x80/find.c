/* Adaptation de Research Unix V7 usr/src/cmd/find.c (contrib/v7/find.c).
 * Copyright (C) Caldera International Inc. 2001-2002. All rights reserved.
 * Voir LICENSE-Caldera.txt. L'arbre V7 garde ses priorités, mais les
 * prédicats sont identifiés par des codes et non des pointeurs de fonction.
 * La descente utilise une pile explicite pour ménager la page 1 du 65C02. */
#include "lib.h"
#include <setjmp.h>
#define EQ(x,y) (strcmp(x,y)==0)
#define WORD(p) (*(u16*)(p))
#define MAXDEPTH 24
enum { AND,OR,NOT,PRINT,LIST,NAME,TYPE,PERM,LINKS,SIZE,INUM,USER,GROUP,NEWER };
struct anode {
    u8 op;
    struct anode *L,*R;
    char *pat;
    char sign;
    u16 value;
    u32 stamp;
};
static struct anode Node[48],*tree;
static int Nn,Randlast,Ai,Argc;
static char **Argv,*Fname,Pathname[200];
static u8 Statb[64],status,printed;
static u16 current;
static u8 batch;
static jmp_buf handler;
static struct anode *e1(void),*e2(void),*e3(void);
static int amatch(char*,char*),umatch(char*,char*);
static void syntax(const char *msg){
    outs("find: ");puts80(msg);longjmp(handler,1);
}
static struct anode *mk(u8 op,struct anode *l,struct anode *r){
    struct anode *p;
    if(Nn>=48)syntax("expression too long");
    p=&Node[Nn++];
    p->op=op;p->L=l;p->R=r;
    return p;
}
static char *nxtarg(void){
    if(Ai>=Argc){Ai=Argc+1;return "";}
    return Argv[Ai++];
}
#include "devdir.h"
static int metadata(u16 i,u8 *buf){
    u8 ok;
    if(i>=32769u&&i<=32793u){
        memset(buf,0,64);
        WORD(buf)=isDisk(i)?0060400:0020600;
        WORD(buf+2)=1;
        return 1;
    }
    if(!i||i>=32768u)return 0;
    if(i>16384)vol->mode(i);
    *os->drive=i>16384?128:0;
    ok=os->getinode(LOCALINO(i),buf,0);
    *os->drive=0;
    return ok&&WORD(buf);
}
/* Dates PDP-11, mot de poids fort en premier. */
static u32 mtime(u8 *b){return ((u32)WORD(b+56)<<16)|WORD(b+58);}
/* Le format long est une extension BSD de la grammaire de find V7. */
#include "calendar.h"
static void listEntry(void){
    u16 mode=WORD(Statb),mask;
    u32 size=((u32)WORD(Statb+8)<<16)|WORD(Statb+10);
    u8 j=0;
    dec80(LOCALINO(current),5);
    dec80((size+511)>>9,6);
    putchar(' ');putchar(isDisk(current)?'b':current>=32768u?'c':(mode&DIR)?'d':'-');
    if(current>16384&&current<32768u)mode&=~0222;
    for(mask=0400;mask;mask>>=1){
        putchar(mode&mask?"rwx"[j]:'-');
        if(++j==3)j=0;
    }
    dec80(WORD(Statb+2),4);
    dec80(WORD(Statb+4),6);
    dec80(WORD(Statb+6),6);
    dec80(size,10);putchar(' ');
    if(mtime(Statb))calendar80(mtime(Statb),0);
    else putchar('-');
    putchar(' ');puts80(Pathname);
}
static struct anode *parse_or(void) { /* parse ALTERNATION (-o)  */
	register struct anode * p1;

	p1 = e1() /* get left operand */ ;
	if(EQ(nxtarg(), "-o")) {
		Randlast--;
		return(mk(OR, p1, parse_or()));
	}
	else if(Ai <= Argc) --Ai;
	return(p1);
}
static struct anode *e1(void) { /* parse CONCATENATION (formerly -a) */
	register struct anode * p1;
	register char *a;

	p1 = e2();
	a = nxtarg();
	if(EQ(a, "-a")) {
And:
		Randlast--;
		return(mk(AND, p1, e1()));
	} else if(EQ(a, "(") || EQ(a, "!") || (*a=='-' && !EQ(a, "-o"))) {
		--Ai;
		goto And;
	} else if(Ai <= Argc) --Ai;
	return(p1);
}
static struct anode *e2(void) { /* parse NOT (!) */

	if(Randlast) {
		syntax("operand follows operand");
	}
	Randlast++;
	if(EQ(nxtarg(), "!"))
		return(mk(NOT, e3(), (struct anode *)0));
	else if(Ai <= Argc) --Ai;
	return(e3());
}
static struct anode *e3(void){
    struct anode *p;
    char *a=nxtarg(),*b,*end;
    u16 i;
    u32 value;
    if(EQ(a,"(")){
        Randlast--;
        p=parse_or();
        if(!EQ(nxtarg(),")"))syntax("missing )");
        return p;
    }
    if(EQ(a,"-ls")){printed=1;return mk(LIST,0,0);}
    if(EQ(a,"-print")){printed=1;return mk(PRINT,0,0);}
    if(!*a)syntax("missing predicate");
    b=nxtarg();
    if(!*b)syntax("missing argument");
    p=mk(0,0,0);
    if(EQ(a,"-name")){
        p->op=NAME;p->pat=b;return p;
    }
    if(EQ(a,"-type")){
        if(!*b||b[1]||!strchr("fdbc",*b))syntax("expected f, d, b or c");
        p->op=TYPE;p->value=*b=='d'?DIR:*b=='c'?0020000:*b=='b'?0060000:REGULAR;
        return p;
    }
    if(EQ(a,"-newer")){
        i=vol->find(b);
        if(!metadata(i,Statb))syntax("reference file not found");
        p->op=NEWER;p->stamp=mtime(Statb);return p;
    }
    if(EQ(a,"-perm"))p->op=PERM;
    else if(EQ(a,"-links"))p->op=LINKS;
    else if(EQ(a,"-inum"))p->op=INUM;
    else if(EQ(a,"-size"))p->op=SIZE;
    else if(EQ(a,"-user"))p->op=USER;
    else if(EQ(a,"-group"))p->op=GROUP;
    else {outs(a);syntax(" unsupported predicate");}
    if((p->op==USER||p->op==GROUP)&&EQ(b,"root"))b="0";
    if(*b=='+'||*b=='-')p->sign=*b++;
    value=strtoul(b,&end,p->op==PERM?8:10);
    if(!*b||*end||value>65535UL||(p->op==PERM&&value>07777))syntax("invalid number");
    p->value=(u16)value;
    return p;
}
static int gmatch(char *s,char *p) /* string match as in glob */
{
	if (*s=='.' && *p!='.') return(0);
	return amatch(s, p);
}

static int amatch(char *s,char *p)
{
	register int cc;
	int scc, k;
	int c, lc;

	scc = *s;
	lc = 077777;
	switch (c = *p) {

	case '[':
		k = 0;
		while (cc = *++p) {
			switch (cc) {

			case ']':
				if (k)
					return(amatch(++s, ++p));
				else
					return(0);

			case '-':
				k |= (lc <= scc) & (scc <= (cc=p[1]));
			}
			if (scc==(lc=cc)) k++;
		}
		return(0);

	case '?':
	caseq:
		if(scc) return(amatch(++s, ++p));
		return(0);
	case '*':
		return(umatch(s, ++p));
	case 0:
		return(!scc);
	}
	if (c==scc) goto caseq;
	return(0);
}

static int umatch(char *s,char *p)
{
	while(*p==42)p++;
        if(*p==0) return(1);
	while(*s)
		if (amatch(s++, p)) return(1);
	return(0);
}

/* Comparaisons V7. Le signe est séparé de la valeur non signée. */
static int scomp(u16 a,u16 b,char s){
    if(s=='+')return a>b;
    if(s=='-')return a<b;
    return a==b;
}
static int evaluate(struct anode *p){
    u16 v,mask;
    u32 length;
    switch(p->op){
    case AND:return evaluate(p->L)&&evaluate(p->R);
    case OR:return evaluate(p->L)||evaluate(p->R);
    case NOT:return !evaluate(p->L);
    case LIST:listEntry();return 1;
    case PRINT:puts80(Pathname);return 1;
    case NAME:return gmatch(Fname,p->pat);
    case TYPE:return (WORD(Statb)&0170000)==p->value;
    case PERM:
        mask=p->sign=='-'?p->value:07777;
        /* L'indicateur a.out interne est caché, comme dans ls. */
        return (WORD(Statb)&mask&06777)==p->value;
    case LINKS:v=WORD(Statb+2);break;
    case USER:v=WORD(Statb+4);break;
    case GROUP:v=WORD(Statb+6);break;
    case SIZE:
        length=((u32)WORD(Statb+8)<<16)|WORD(Statb+10);
        v=(length+511)>>9;break;
    case INUM:v=LOCALINO(current);break;
    case NEWER:return mtime(Statb)>p->stamp;
    default:return 0;
    }
    return scomp(v,p->value,p->sign);
}
struct frame {u16 ino,offset,len;};
static struct frame stack[MAXDEPTH];
static void warning(const char *why){
    outs("find: ");outs(Pathname);outs(": ");puts80(why);status=1;
}
static void descend(char *name){
    struct frame *f;
    struct {u16 ino;char name[15];} ent;
    u16 depth=0,i,n,len;
    if(strlen(name)>=sizeof(Pathname)){warning("path too long");return;}
    strcpy(Pathname,name);
    len=strlen(name);
    while(len>1&&Pathname[len-1]=='/')Pathname[--len]=0;
    current=vol->find(Pathname);
    for(;;){
        if(REG(0xc000)==0x83){REG(0xc010)=0;syntax("interrupt");}
        if(!(++batch&7))os->yieldCPU();
        if(!metadata(current,Statb)){warning("cannot stat");goto sibling;}
        Fname=strrchr(Pathname,'/');
        Fname=Fname&&Fname[1]?Fname+1:Pathname;
        if(evaluate(tree)&&!printed)puts80(Pathname);
        if((WORD(Statb)&0170000)==DIR){
            if(depth==MAXDEPTH){warning("depth limit");goto sibling;}
            for(i=0;i<depth;i++)if(stack[i].ino==current){
                warning("directory loop");goto sibling;
            }
            f=&stack[depth++];f->ino=current;f->offset=0;f->len=strlen(Pathname);
        }
sibling:
        while(depth){
            f=&stack[depth-1];
            Pathname[f->len]=0;
            if(f->offset==65520u){warning("directory too large");depth--;continue;}
            n=directoryEntry(f->ino,f->offset,&ent);
            if(n!=16){
                if(f->offset<vol->size(f->ino))warning("directory read error");
                depth--;continue;
            }
            f->offset+=16;ent.name[14]=0;
            if(!ent.ino||EQ(ent.name,".")||EQ(ent.name,".."))continue;
            if((ent.ino>8192&&f->ino!=devDir)||!*ent.name||strchr(ent.name,'/')){warning("bad entry");continue;}
            if(f->len+1+strlen(ent.name)>=sizeof(Pathname)){warning("path too long");continue;}
            if(Pathname[f->len-1]!='/')strcat(Pathname,"/");
            strcat(Pathname,ent.name);
            current=CHILDINO(f->ino,ent.ino);
            break;
        }
        if(!depth)return;
    }
}
int program(int argc,char **argv){
    int i,first;
    if(setjmp(handler))return 2;
    Argc=argc;Argv=argv;
    for(Ai=1;Ai<argc;Ai++)
        if(*argv[Ai]=='-'||EQ(argv[Ai],"!")||EQ(argv[Ai],"("))break;
    first=Ai;
    if(first==1)syntax("usage: find path ... [expression]");
    if(first==argc){tree=mk(PRINT,0,0);printed=1;}
    else{
        if(argc-first>24)syntax("expression too long");
        tree=parse_or();
        if(Ai<argc)syntax("unexpected argument");
    }
    for(i=1;i<first;i++)descend(argv[i]);
    return status;
}
