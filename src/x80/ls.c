/* Research Unix V7 usr/src/cmd/ls.c. Adaptation BSD65 / a.out.
 * Copyright (C) Caldera International Inc. 2001-2002. All rights reserved.
 * Voir LICENSE-Caldera.txt. L'original se trouve dans contrib/v7/ls.c.
 * Syntaxe ANSI, pool fixe, lecture V7 par inode, -F et colonnes BSD. */
#include "lib.h"
#include "calendar.h"
#include "devdir.h"
#define NFILES 224
#define DIRSIZ 14
#define S_IREAD 0400
#define S_IWRITE 0200
#define S_IEXEC 0100
#define S_ISUID 04000
#define S_ISGID 02000
#define S_ISVTX 01000
#define ISARG 0100000
struct lbuf {
	union {
		char	lname[15];
		char	*namep;
	} ln;
	char	ltype;
	short	lnum;
	short	lflags;
	short	lnl;
	short	luid;
	short	lgid;
	long	lsize;
	long	lmtime;
};

signed char aflg, dflg, lflg, sflg, tflg, uflg, iflg, fflg, gflg, cflg;
int	rflg	= 1;

static struct lbuf pool[NFILES], *flist[NFILES];
#ifdef ARG_INODES
/* The result pool is unused during expansion. Each output index is
 * strictly below the current input index, even after option parsing. */
void argument_inode(unsigned index, u16 inode)
{
    if (index < NFILES) pool[index].lnum = inode <= 8192 ? inode : 0;
}
#endif
static struct lbuf **firstp=flist, **lastp=flist;
static int flags;
static signed char statreq,Fflg,Cflg;
static u8 status;

/* Clear the keyboard strobe only for Ctrl-C. Keep typeahead intact. */
static u8 cancelled(void){
    if(REG(0xc000)==0x83){
        REG(0xc010)=0;
        status=130;
    }
    return status==130;
}
static long tblocks;
static char *filename(struct lbuf *p){
    return (p->lflags&ISARG)?p->ln.namep:p->ln.lname;
}
static long nblock(long size) {return ((size+511)>>9);}
static void select(int *pairp);
int	m1[] = { 1, S_IREAD>>0, 'r', '-' };
int	m2[] = { 1, S_IWRITE>>0, 'w', '-' };
int	m3[] = { 2, S_ISUID, 's', S_IEXEC>>0, 'x', '-' };
int	m4[] = { 1, S_IREAD>>3, 'r', '-' };
int	m5[] = { 1, S_IWRITE>>3, 'w', '-' };
int	m6[] = { 2, S_ISGID, 's', S_IEXEC>>3, 'x', '-' };
int	m7[] = { 1, S_IREAD>>6, 'r', '-' };
int	m8[] = { 1, S_IWRITE>>6, 'w', '-' };
int	m9[] = { 2, S_ISVTX, 't', S_IEXEC>>6, 'x', '-' };

int	*m[] = { m1, m2, m3, m4, m5, m6, m7, m8, m9};

static void pmode(int aflag)
{
	register int **mp;

	flags = aflag;
	for (mp = &m[0]; mp < &m[sizeof(m)/sizeof(m[0])];)
		select(*mp++);
}

static void select(int *pairp)
{
	register int n;

	n = *pairp++;
	while (--n>=0 && (flags&*pairp++)==0)
		pairp++;
	putchar(*pairp);
}


static int compar(struct lbuf **pp1,struct lbuf **pp2)
{
	register struct lbuf *p1, *p2;

	p1 = *pp1;
	p2 = *pp2;
	if (dflg==0) {
		if (p1->lflags&ISARG && p1->ltype=='d') {
			if (!(p2->lflags&ISARG && p2->ltype=='d'))
				return(1);
		} else {
			if (p2->lflags&ISARG && p2->ltype=='d')
				return(-1);
		}
	}
	if (tflg) {
		if(p2->lmtime == p1->lmtime)
			return(0);
		if(p2->lmtime > p1->lmtime)
			return(rflg);
		return(-rflg);
	}
	return(rflg * strcmp(p1->lflags&ISARG? p1->ln.namep: p1->ln.lname,
				p2->lflags&ISARG? p2->ln.namep: p2->ln.lname));
}

/* Le mode V7 et les champs 16 bits sont little-endian.
 * Les longs PDP-11 commencent par le mot fort. */
#define W(n) (*(u16*)(node+(n)))
#define L(n) (((u32)W(n)<<16)|W((n)+2))
static struct lbuf *gstat(char *file,int argfl,u16 ino) {
    u8 node[64];
    struct lbuf *rep;
    if(lastp>=flist+NFILES){
        if(!status)puts80("ls: too many files");
        status=1;return 0;
    }
    rep=&pool[lastp-flist];
#ifdef ARG_INODES
    if(argfl && !ino)ino=vol->find(file);
#else
    if(argfl)ino=vol->find(file);
#endif
    rep->lnum=ino; rep->ltype='-';rep->lflags=0;
    if(argfl||statreq){
        if(ino>=32768u){
            rep->ltype=(vol->mode(ino)&DIR)?'d':(isDisk(ino)?'b':'c');
            rep->lflags=ino==32768u?0555:vol->mode(ino)&07777;
            rep->lnl=1;rep->lsize=vol->size(ino);
            rep->luid=rep->lgid=0;rep->lmtime=0;
        }else{
            if(ino>16384)vol->mode(ino);
    *os->drive=ino>16384?128:0;
            if(!os->getinode(LOCALINO(ino),node,0)){
                *os->drive=0;outs(file);puts80(" not found");status=1;return 0;
            }
            *os->drive=0;
            rep->lflags=W(0)&06777; /* 01000 réservé au chargeur a.out */
            if(ino>16384)rep->lflags&=~0222;
            if((W(0)&0170000)==040000)rep->ltype='d';
            if((W(0)&0170000)==0010000)rep->ltype='p';
            rep->lnl=W(2);rep->luid=W(4);rep->lgid=W(6);rep->lsize=L(8);
            if(uflg)rep->lmtime=L(52);
            else if(cflg)rep->lmtime=L(60);
            else rep->lmtime=L(56);
        }
        tblocks+=nblock(rep->lsize);
    }
    *lastp++=rep;
    return rep;
}
static void readdir80(u16 dir){
    struct {u16 d_ino;char d_name[15];} dentry;
    struct lbuf *ep;
    u16 off=0;
    tblocks=0;dentry.d_name[14]=0;
    while(off<65520u&&directoryEntry(dir,off,&dentry)==16){
        if(cancelled())return;
        if(!(off&255))os->yieldCPU();
        off+=16;

        if(!dentry.d_ino||(!aflg&&*dentry.d_name=='.'))continue;
        ep=gstat(dentry.d_name,0,CHILDINO(dir,dentry.d_ino));
        if(!ep)break;
        strcpy(ep->ln.lname,dentry.d_name);
    }
}
/* Tri des pointeurs de V7. Pas de malloc sur la cible. */
static void sortlist(struct lbuf **base){
    struct lbuf **i,**j,*cur;
    if(base==lastp)return;
    for(i=base+1;i<lastp;i++){
        if(cancelled())return;
        cur=*i;
        for(j=i;j>base&&compar(j-1,&cur)>0;j--) *j=*(j-1);
        *j=cur;
    }
}
static char suffix(struct lbuf *p){
    if(!Fflg)return 0;
    if(p->ltype=='d')return '/';
    if(p->lflags&0111)return '*';
    return 0;
}
static void pentry(struct lbuf *p) {
    int t;
    char mark;
    if(iflg){dec80(p->lnum,5);putchar(' ');}
    if(sflg){dec80(nblock(p->lsize),4);putchar(' ');}
    if(lflg){
        putchar(p->ltype);pmode(p->lflags);
        dec80(p->lnl,3);putchar(' ');
        t=gflg?p->lgid:p->luid;
        if(!t)outs("root  ");else dec80(t,6);
        dec80(p->lsize,8);putchar(' ');
        /* Les inodes sans date affichent un tiret, jamais la date système. */
        if(p->lmtime)calendar80(p->lmtime,0);else outs("               -");
        putchar(' ');
    }
    outs(filename(p));mark=suffix(p);if(mark)putchar(mark);
}
/* Extension -C. Remplissage par colonnes sur 80 caractères. */
static void columns(struct lbuf **base) {
    int n=lastp-base,width=1,cols=1,rows,r,i,len;
    struct lbuf *p;
    if(Cflg&&!lflg&&!iflg&&!sflg){
        for(i=0;i<n;i++){
            p=base[i];len=strlen(filename(p))+(suffix(p)!=0)+2;
            if(len>width)width=len;
        }
        cols=REG(0xe063)/width;
        if(!cols)cols=1;
    }
    rows=(n+cols-1)/cols;
    for(r=0;r<rows;r++){
        if(cancelled())return;
        for(i=r;i<n;i+=rows){
            p=base[i];pentry(p);
            if(i+rows<n){
                len=strlen(filename(p))+(suffix(p)!=0);
                while(len++<width)putchar(' ');
            }
        }
        putchar(10);
    }
}
int program(int argc,char **argv){
    int i;
#ifdef ARG_INODES
    char **base = argv;
    int original_count = argc;
#endif
    struct lbuf *ep,**epp,**slastp;
    Cflg=!*os->destination&&!*os->capture;
    --argc;
    while(argc>0&&argv[1][0]=='-'&&argv[1][1]){
        argv++;argc--;
        if(!strcmp(*argv,"--"))break;
        while (*++*argv) switch (**argv) {
		case 'a':
			aflg++;
			continue;

		case 's':
			sflg++;
			statreq++;
			continue;

		case 'd':
			dflg++;
			continue;

		case 'g':
			gflg++;
			continue;

		case 'l':
			lflg++;
			statreq++;
			continue;

		case 'r':
			rflg = -1;
			continue;

		case 't':
			tflg++;
			statreq++;
			continue;

		case 'u':
			uflg++;
			continue;

		case 'c':
			cflg++;
			continue;

		case 'i':
			iflg++;
			continue;

		case 'f':
			fflg++;
			continue;


        case 'C': Cflg=1;continue;
        case '1': Cflg=0;continue;
        case 'F': Fflg=statreq=1;continue;
        default:puts80("usage: ls [-1CFacdfiglrstu] [file ...]");return 2;
        }
    }
	if (fflg) {
		aflg++;
		lflg = 0;
		sflg = 0;
		tflg = 0;
		statreq = Fflg;
	}

    if(argc==0){argc=1;argv[1]=".";}
    for(i=0;i<argc;i++){
        if(cancelled())return status;
#ifdef ARG_INODES
        ++argv;
#endif
#ifdef ARG_INODES
        {
            unsigned index = argv - base;
            u16 hint = index < original_count && index < NFILES ? pool[index].lnum : 0;
            /* A mount may hide a directory entry on the root volume. */
            if (hint && (vol->mode(hint) & DIR)) hint = 0;
            ep = gstat(*argv, 1, hint);
        }
#else
        ep=gstat(*++argv,1,0);
#endif
        if(!ep)continue;
        ep->ln.namep=*argv;
        ep->lflags|=ISARG;
    }
    if(!fflg)sortlist(firstp);
    slastp=lastp;
    for(epp=firstp;epp<slastp;epp++){
        if(cancelled())return status;
        ep=*epp;
        if(ep->ltype=='d'&&!dflg){
            if(argc>1){putchar(10);outs(ep->ln.namep);puts80(":");}
            lastp=slastp;
            if(ep->lnum>=32768u){vol->list(ep->lnum);continue;}
            else readdir80(ep->lnum);
            if(cancelled())return status;
            if(!fflg)sortlist(slastp);
            if(cancelled())return status;
            if(lflg||sflg){outs("total ");dec80(tblocks,1);putchar(10);}
            columns(slastp);
        }else{pentry(ep);putchar(10);}
    }
    return status;
}
