/* Adapted from UNIX V7 usr/src/cmd, see contrib/v7 and LICENSE-Caldera.txt. */
/*
 * od -- octal (also hex, decimal, and character) dump
 */

#include "v7input.h"
#define printf(s) outs(s)
static void offset(char *);
static void putn(u32,int,int);
static void dumpline(u32,u16 *,int);
static void putx(unsigned,int);
static void pre(int);
static void cput(int);

#ifdef HEXVIEW
/* hd uses od's address, input and repeated-line handling. */
static void hexline(u32 a,u8 *bytes,int n){
    int i;
    putn(a,16,8);
    for(i=0;i<16;i++){
        if(i==8)putchar(' ');
        putchar(' ');
        if(i<n)putn(bytes[i],16,2);
        else outs("  ");
    }
    outs("  |");
    for(i=0;i<n;i++)
        putchar(bytes[i]>=32 && bytes[i]<127?bytes[i]:'.');
    puts80("|");
}
#endif

u16	word[8];
u16	lastword[8];
int	conv;
int	base =	010;
int	max;
u32 addr;

int program(int argc,char **argv)
{
	register char *p;
	int n, f, same;
	char *name=0;


	argv++;
	f = 0;
	if(argc > 1) {
		p = *argv;
		if(*p == '-') {
			p++;
			while(*p != '\0') {
				switch(*p++) {
				default: puts80("od: use -odxhcb"); return 2;
				case 'o':
					conv |= 001;
					f = 6;
					break;
				case 'd':
					conv |= 002;
					f = 5;
					break;
				case 'x':
				case 'h':
					conv |= 010;
					f = 4;
					break;
				case 'c':
					conv |= 020;
					f = 7;
					break;
				case 'b':
					conv |= 040;
					f = 7;
					break;
				}
				if(f > max)
					max = f;
			}
			argc--;
			argv++;
		}
	}
	if(!conv) {
		max = 6;
		conv = 1;
	}
	if(argc>1 && **argv!='+'){
        name=*argv++;
        argc--;
    }
    if(argc>2 || !openInput(name)){puts80("dump: cannot read input");return 1;}
    if(argc>1)offset(*argv);
    same=-1;
    for(;;){
        /* Poll between lines even while collapsing identical blocks. */
        if(REG(0xc000)==0x83 || (os->monitor->serialKey && *os->monitor->tty && os->monitor->serialKey()==3)){
            REG(0xc010)=0;
            if(!*os->capture && !*os->destination)puts80("^C");
            return 130;
        }
        memset(word,0,sizeof(word));
        if(!*os->capture && !*os->destination && !(addr&255)){os->refresh();os->yieldCPU();}
        n=readInput(word,sizeof(word));
        if(n<0){puts80("read error");return 1;}
        if(!n)break;
        if(same>=0 && n==16 && !memcmp(lastword,word,16)){
            if(!same)puts80("*");
            same=1;
        }else{
#ifdef HEXVIEW
            hexline(addr,(u8*)word,n);
#else
            dumpline(addr,word,(n+1)/2);
#endif
            same=0;
            memcpy(lastword,word,16);
        }
        addr+=n;
    }
#ifdef HEXVIEW
    putn(addr,16,8);
#else
    putn(addr,base,7);
#endif
    putchar(10);
    return 0;
}

static void dumpline(u32 a,u16 *w,int n)
{
	int i,f,c;

	f = 1;
	for(c=1; c<=040; c<<=1) {
		if((c&conv) == 0)
			continue;
		if(f) {
			putn(a, base, 7);
			putchar(' ');
			f = 0;
		} else
			putchar('\t');
		for (i=0; i<n; i++) {
			putx(w[i], c);
			putchar(i==n-1? '\n': ' ');
		}
	}
}

static void putx(unsigned n,int c)
{

	switch(c) {
	case 001:
		pre(6);
		putn((long)n, 8, 6);
		break;
	case 002:
		pre(5);
		putn((long)n, 10, 5);
		break;
	case 010:
		pre(4);
		putn((long)n, 16, 4);
		break;
	case 020:
		pre(7);
		{
			u16 sn = n;
			cput(*(char *)&sn);
			putchar(' ');
			cput(*((char *)&sn + 1));
			break;
		}
	case 040:
		pre(7);
		{
			u16 sn = n;
			putn((long)(*(char *)&sn)&0377, 8, 3);
			putchar(' ');
			putn((long)(*((char *)&sn + 1))&0377, 8, 3);
			break;
		}
	}
}

static void cput(int c)
{
	c &= 0377;
	if(c>037 && c<0177) {
		printf("  ");
		putchar(c);
		return;
	}
	switch(c) {
	case '\0':
		printf(" \\0");
		break;
	case '\b':
		printf(" \\b");
		break;
	case '\f':
		printf(" \\f");
		break;
	case '\n':
		printf(" \\n");
		break;
	case '\r':
		printf(" \\r");
		break;
	case '\t':
		printf(" \\t");
		break;
	default:
		putn((long)c, 8, 3);
	}
}

static void putn(u32 n,int b,int c)
{
	int d;

	if(!c)
		return;
    /* Shifts avoid two software 32-bit divisions per hex digit. */
    if(b==16){
        putn(n>>4,b,c-1);
        d=n&15;
    }else if(b==8){
        putn(n>>3,b,c-1);
        d=n&7;
    }else{
        putn(n/b,b,c-1);
        d=n%b;
    }
	if (d > 9)
		putchar(d-10+'a');
	else
		putchar(d+'0');
}

static void pre(int n)
{
	int i;

	for(i=n; i<max; i++)
		putchar(' ');
}

static void offset(char *s)
{
	register char *p;
	u32 a;
	int d;

	if (*s=='+')
		s++;
	if (*s=='x') {
		s++;
		base = 16;
	} else if (*s=='0' && s[1]=='x') {
		s += 2;
		base = 16;
	} else if (*s == '0')
		base = 8;
	p = s;
	while(*p) {
		if (*p++=='.')
			base = 10;
	}
	for (a=0; *s; s++) {
		d = *s;
		if(d>='0' && d<='9')
			a = a*base + d - '0';
		else if (d>='a' && d<='f' && base==16)
			a = a*base + d + 10 - 'a';
		else
			break;
	}
	if (*s == '.')
		s++;
	if(*s=='b' || *s=='B')
		a *= 512;
	position=a;
	addr = a;
}
