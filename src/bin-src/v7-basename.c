/* UNIX V7, voir contrib/v7 et LICENSE-Caldera.txt */
#include "io.h"
#define PROGRAM_NAME "basename"
#include "argv.h"
static int program(int argc,char **argv)
{
	register char *p1, *p2, *p3;

	if (argc < 2) {
		emit('\n');
		return 1;
	}
	p1 = argv[1];
	p2 = p1;
	while (*p1) {
		if (*p1++ == '/')
			p2 = p1;
	}
	if (argc>2) {
		for(p3=argv[2]; *p3; p3++) 
			;
		while(p1>p2 && p3>argv[2])
			if(*--p3 != *--p1)
				goto output;
		*p1 = '\0';
	}
output:
	puts65(p2);
	return 0;
}
