/* UNIX V7, voir contrib/v7 et LICENSE-Caldera.txt */
#include "io.h"
#define PROGRAM_NAME "echo"
#define MAX_ARGS 41
#include "argv.h"
static int program(int argc,char **argv)
{
	register int i, nflg;

	nflg = 0;
	if(argc > 1 && argv[1][0] == '-' && argv[1][1] == 'n') {
		nflg++;
		argc--;
		argv++;
	}
	for(i=1; i<argc; i++) {
		text(argv[i]);
		if (i < argc-1)
			emit(' ');
	}
	if(nflg == 0)
		emit('\n');
	return 0;
}
