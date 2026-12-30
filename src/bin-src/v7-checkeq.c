/* V7 checkeq.c adapted to the BRK stream ABI. */
#define PROGRAM_NAME "checkeq"
#include "v7stream.h"
static int delim;
static void check(Reader *f)
{
	int start, line, eq, ndel, totdel;
	static char in[600];
    char *p;

	start = eq = line = ndel = totdel = 0;
	while (readline7(f,in,600)) {
		line++;
		ndel = 0;
		for (p = in; *p; p++)
			if (*p == delim)
				ndel++;
		if (*in=='.' && *(in+1)=='E' && *(in+2)=='Q') {
			if (eq++)
				{text("   Spurious EQ, line ");number(line);emit(10);}
			if (totdel)
				{text("   EQ in ");emit(delim);emit(delim);text(", line ");number(line);emit(10);}
		} else if (*in=='.' && *(in+1)=='E' && *(in+2)=='N') {
			if (eq==0)
				{text("   Spurious EN, line ");number(line);emit(10);}
			else
				eq = 0;
			if (totdel > 0)
				{text("   EN in ");emit(delim);emit(delim);text(", line ");number(line);emit(10);}
			start = 0;
		} else if (eq && *in=='d' && *(in+1)=='e' && *(in+2)=='l' && *(in+3)=='i' && *(in+4)=='m') {
			for (p=in+5; *p; p++)
				if (*p != ' ') {
					if (*p == 'o' && *(p+1) == 'f')
						delim = 0;
					else {
						delim = *p;
						ndel = totdel = 0;
					}
					break;
				}
			if (delim == 0)
				{text("   Delim off, line ");number(line);emit(10);}
			else
				{text("   New delims ");emit(delim);emit(delim);text(", line ");number(line);emit(10);}
		}
		if (ndel > 0 && eq > 0)
			{text("   ");emit(delim);emit(delim);text(" in EQ, line ");number(line);emit(10);}
		if (ndel == 0)
			continue;
		totdel += ndel;
		if (totdel%2) {
			if (start == 0)
				start = line;
			else {
				{text("   ");number(line-start+1);text(" line ");emit(delim);emit(delim);text(", lines ");number(start);text("-");number(line);emit(10);}
				start = line;
			}
		} else {
			if (start > 0) {
				{text("   ");number(line-start+1);text(" line ");emit(delim);emit(delim);text(", lines ");number(start);text("-");number(line);emit(10);}
				start = 0;
			}
			totdel = 0;
		}
	}
	if (totdel)
		{text("   Unfinished ");emit(delim);emit(delim);emit(10);}
	if (eq)
		{text("   Unfinished EQ");emit(10);}
}

static int program(int ac,char **av){
    int i=1;
    if(ac>1&&!strncmp(av[1],"-d",2)){delim=av[1][2];i++;}
    if(i==ac){attach(&left,"-");check(&left);}
    for(;i<ac;i++){
        text(av[i]);puts65(":");attach(&left,av[i]);
        check(&left);finish(&left);
    }
    return 0;
}
