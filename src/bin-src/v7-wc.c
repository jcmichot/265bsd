/* UNIX V7 wc, contrib/v7/wc.c, LICENSE-Caldera.txt.
 * Lecture par blocs, présentation compacte sur écran Apple II. */
#include "io.h"
#define PROGRAM_NAME "wc"
#include "argv.h"
extern void closefd(void);
static void wcp(char *wd,u32 charct,u32 wordct,u32 linect){
    while(*wd){
        switch(*wd++){
        case 'l': number(linect);break;
        case 'w': number(wordct);break;
        case 'c': number(charct);break;
        default: error("usage: wc [-lwc] [file ...]");
        }
        if(*wd)emit(' ');
    }
}
static int program(int argc,char **argv)
{
	int i, token;
	u8 fp,n,j;
	u32 linect, wordct, charct;
	u32 tlinect=0, twordct=0, tcharct=0;
	char *wd;
	register int c;

	wd = "lwc";
	if(argc > 1 && *argv[1] == '-' && argv[1][1]) {
		wd = ++argv[1];
		argc--;
		argv++;
	}

	i = 1;
	do {
        fp=argc>1 && strcmp(argv[i],"-")?openfile(argv[i],0):0;
		linect = 0;
		wordct = 0;
		charct = 0;
		token = 0;
        while((n=readbuf(fp))!=0)for(j=0;j<n;j++){
            c=BUF[j];
			charct++;
			if(' '<c&&c<0177) {
				if(!token) {
					wordct++;
					token++;
				}
				continue;
			}
			if(c=='\n')
				linect++;
			else if(c!=' '&&c!='\t')
				continue;
			token = 0;
		}
		/* print lines, words, chars */
		wcp(wd, charct, wordct, linect);
		if(argc>2) {
			{emit(' ');puts65(argv[i]);}
		} else
			emit(10);
		if(fp){FD=fp;closefd();}
		tlinect += linect;
		twordct += wordct;
		tcharct += charct;
	} while(++i<argc);
	if(argc > 2) {
		wcp(wd, tcharct, twordct, tlinect);
		puts65(" total");
	}
    return 0;
}
