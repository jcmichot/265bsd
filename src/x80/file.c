/* Adapted from UNIX V7 usr/src/cmd, see contrib/v7 and LICENSE-Caldera.txt. */
#include "lib.h"
#include <ctype.h>
#include "applefile.h"
#define printf(s) outs(s)
static int lookup(char **);
static int ccom(void);
static int ascom(void);
static int english(char *,int);
int in;
int i  = 0;
char buf[528];
char *fort[] = {
	"function","subroutine","common","dimension","block","integer",
	"real","data","double",0};
char *asc[] = {
	"sys","mov","tst","clr","jmp","lda","sta","jsr","ldx","ldy",0};
char *c[] = {
	"int","char","float","double","struct","extern",0};
char *as[] = {
	"globl","byte","even","text","data","bss","comm",0};

static u8 typeError;
static void type(char *file){
    int j,nl;
    char ch;
    u16 ino=vol->find(file),mode;
    Exec *a=(Exec*)buf;
    outs(file);outs(": ");
    if(!ino){puts80("cannot stat");typeError=1;return;}
    if(isDisk(ino)){puts80("block special");return;}
    if(ino==32769u || ino==32770u){puts80("character special");return;}
    mode=vol->mode(ino);
    switch(mode&0170000){
    case 0040000:puts80("directory");return;
    case 0060000:puts80("block special");return;
    case 0020000:puts80("character special");return;
    }
    switch(appleType(ino)){
    case 252:puts80("Applesoft BASIC tokenized program");return;
    case 250:puts80("Integer BASIC tokenized program");return;
    }
    memset(buf,0,sizeof(buf));
    in=vol->size(ino)>512?512:(int)vol->size(ino);
    if(!in){puts80("empty");return;}
    if(vol->read(ino,0,buf,in)!=in){puts80("read error");typeError=1;return;}
    if(in>=16 && a->magic==OMAGIC && !a->entry && (a->flags&128)){
        puts80("BSD65 a.out 0407 relocatable object");return;
    }
    if(in>=16 && a->magic==OMAGIC && (a->entry==0x8000 || (a->entry==0x7000 && a->flags==A_CALL))){
        if(!a->codeSize || 16UL+a->codeSize+a->data+a->reloc+(a->flags==1025?((u32)a->syms<<16):a->syms)!=vol->size(ino)){
            puts80("invalid BSD65 a.out");return;
        }
        outs("BSD65 a.out 0407 ");
        outs(a->flags&A_VM?"VM":"65C02");
        if(a->flags==(A_MULTI|A_PROC))outs(in>=28&&!memcmp(buf+24,"BR32",4)?" BRK32":" MP1");else if(a->flags&(A_BANKED|A_MULTI))outs(" RAMWorks");
        if(a->entry==0x7000)outs(" X80 20K");
        if(a->flags&A_AUTO)outs(" R65B");
        if(a->flags&A_RELOC)outs(a->reloc?" relocatable":" AUX-safe");
        if(a->flags&A_SHELL)outs(" shell");
        if(a->flags&A_NET)outs(" W5100");
        if(a->flags&64)outs(" CS8900A");
        puts80(" executable");
        return;
    }
    if(in>=8 && !memcmp(buf,"!<arch>\n",8)){puts80("archive");return;}
	switch(*(u16 *)buf) {

	case 0410:
		printf("pure ");
		goto exec;

	case 0411:
		printf("separate ");

	case 0407:
exec:
		printf("executable");
		if(((int *)buf)[4] != 0)
			printf(" not stripped");
		printf("\n");
		goto out;

	case 0177555:
		printf("old archive\n");
		goto out;

	case 0177545:
		printf("archive\n");
		goto out;
	}

	i = 0;
	if(ccom() == 0)goto notc;
	while(buf[i] == '#'){
		j = i;
		while(buf[i++] != '\n'){
			if(i - j > 255){
				printf("data\n"); 
				goto out;
			}
			if(i >= in)goto notc;
		}
		if(ccom() == 0)goto notc;
	}
check:
	if(lookup(c) == 1){
		while((ch = buf[i++]) != ';' && ch != '{')if(i >= in)goto notc;
		printf("c program text");
		goto outa;
	}
	nl = 0;
	while(buf[i] != '('){
		if(buf[i] <= 0)
			goto notas;
		if(buf[i] == ';'){
			i++; 
			goto check; 
		}
		if(buf[i++] == '\n')
			if(nl++ > 6)goto notc;
		if(i >= in)goto notc;
	}
	while(buf[i] != ')'){
		if(buf[i++] == '\n')
			if(nl++ > 6)goto notc;
		if(i >= in)goto notc;
	}
	while(buf[i] != '{'){
		if(buf[i++] == '\n')
			if(nl++ > 6)goto notc;
		if(i >= in)goto notc;
	}
	printf("c program text");
	goto outa;
notc:
	i = 0;
	while(buf[i] == 'c' || buf[i] == '#'){
		while(buf[i++] != '\n')if(i >= in)goto notfort;
	}
	if(lookup(fort) == 1){
		printf("fortran program text");
		goto outa;
	}
notfort:
	i=0;
	if(ascom() == 0)goto notas;
	j = i-1;
	if(buf[i] == '.'){
		i++;
		if(lookup(as) == 1){
			printf("assembler program text"); 
			goto outa;
		}
		else if(j>=0 && buf[j] == '\n' && isalpha(buf[j+2])){
			printf("roff, nroff, or eqn input text");
			goto outa;
		}
	}
	while(lookup(asc) == 0){
		if(ascom() == 0)goto notas;
		while(buf[i] != '\n' && buf[i++] != ':')
			if(i >= in)goto notas;
		while(buf[i] == '\n' || buf[i] == ' ' || buf[i] == '\t')if(i++ >= in)goto notas;
		j = i-1;
		if(buf[i] == '.'){
			i++;
			if(lookup(as) == 1){
				printf("assembler program text"); 
				goto outa; 
			}
			else if(j>=0 && buf[j] == '\n' && isalpha(buf[j+2])){
				printf("roff, nroff, or eqn input text");
				goto outa;
			}
		}
	}
	printf("assembler program text");
	goto outa;
notas:
	for(i=0; i < in; i++)if(!buf[i] || (buf[i]&0200)){
		if (buf[0]=='\100' && buf[1]=='\357') {
			printf("troff output\n");
			goto out;
		}
		printf("data\n"); 
		goto out; 
	}
	if (mode&0111)
		printf("commands text");
	else
	    if (english(buf, in))
		printf("English text");
	else
	    printf("ascii text");
outa:
	while(i < in)
		if((buf[i++]&0377) > 127){
			printf(" with garbage\n");
			goto out;
		}
	printf("\n");
out:;
}
static int lookup(char **tab)
{
	char r;
	int k,j,l;
	while(buf[i] == ' ' || buf[i] == '\t' || buf[i] == '\n')i++;
	for(j=0; tab[j] != 0; j++){
		l=0;
		for(k=i; ((r=tab[j][l++]) == buf[k] && r != '\0');k++);
		if(r == '\0')
			if(buf[k] == ' ' || buf[k] == '\n' || buf[k] == '\t'
			    || buf[k] == '{' || buf[k] == '/'){
				i=k;
				return(1);
			}
	}
	return(0);
}
static int ccom(void){
	char cc;
	while((cc = buf[i]) == ' ' || cc == '\t' || cc == '\n')if(i++ >= in)return(0);
	if(buf[i] == '/' && buf[i+1] == '*'){
		i += 2;
		while(buf[i] != '*' || buf[i+1] != '/'){
			if(buf[i] == '\\')i += 2;
			else i++;
			if(i >= in)return(0);
		}
		if((i += 2) >= in)return(0);
	}
	if(buf[i] == '\n')if(ccom() == 0)return(0);
	return(1);
}
static int ascom(void){
	while(buf[i] == '/'){
		i++;
		while(buf[i++] != '\n')if(i >= in)return(0);
		while(buf[i] == '\n')if(i++ >= in)return(0);
	}
	return(1);
}

static int english(char *bp,int n)
{
# define NASC 128
	static int ct[NASC];
	int j,vow,freq,rare;
	int badpun = 0, punct = 0;
	if (n<50) return(0); /* no point in statistics on squibs */
	for(j=0; j<NASC; j++)
		ct[j]=0;
	for(j=0; j<n; j++)
	{
		if (bp[j]<NASC)
			ct[bp[j]|040]++;
		switch (bp[j])
		{
		case '.': 
		case ',': 
		case ')': 
		case '%':
		case ';': 
		case ':': 
		case '?':
			punct++;
			if ( j < n-1 &&
			    bp[j+1] != ' ' &&
			    bp[j+1] != '\n')
				badpun++;
		}
	}
	if (badpun*5 > punct)
		return(0);
	vow = ct['a'] + ct['e'] + ct['i'] + ct['o'] + ct['u'];
	freq = ct['e'] + ct['t'] + ct['a'] + ct['i'] + ct['o'] + ct['n'];
	rare = ct['v'] + ct['j'] + ct['k'] + ct['q'] + ct['x'] + ct['z'];
	if (2*ct[';'] > ct['e']) return(0);
	if ( (ct['>']+ct['<']+ct['/'])>ct['e']) return(0); /* shell file test */
	return (vow*5 >= n-ct[' '] && freq >= 10*rare);
}

int program(int argc,char **argv){
    static char names[128],chunk[128];
    u16 ino,k,n,len=0;
    u32 pos,size;
    if(argc<2){puts80("usage: file [-f list] file ...");return 2;}
    if(strcmp(argv[1],"-f")){
        for(k=1;k<argc;k++)type(argv[k]);
    }else{
        if(argc!=3 || !(ino=vol->find(argv[2])) ||
           (vol->mode(ino)&0170000)!=REGULAR){puts80("cannot open list");return 1;}
        size=vol->size(ino);
        for(pos=0;pos<size;pos+=n){
            n=size-pos>128?128:(u16)(size-pos);
            if(vol->read(ino,pos,chunk,n)!=n)return 1;
            for(k=0;k<n;k++){
                if(chunk[k]=='\n'||chunk[k]=='\r'){
                    names[len]=0;
                    if(len)type(names);
                    len=0;
                }else if(len<127)names[len++]=chunk[k];
                else return 1;
            }
        }
        names[len]=0;
        if(len)type(names);
    }
    return typeError;
}
