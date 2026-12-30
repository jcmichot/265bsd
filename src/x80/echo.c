/* UNIX V7, voir contrib/v7 et LICENSE-Caldera.txt */
#include "lib.h"
int program(int argc,char **argv)
{
	register int i, nflg;

	nflg = 0;
	if(argc > 1 && argv[1][0] == '-' && argv[1][1] == 'n') {
		nflg++;
		argc--;
		argv++;
	}
	for(i=1; i<argc; i++) {
		outs(argv[i]);
		if (i < argc-1)
			putchar(' ');
	}
	if(nflg == 0)
		putchar('\n');
	return 0;
}
