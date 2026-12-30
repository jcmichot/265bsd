#ifdef LONG_ARGS
#include "longargs.h"
static int program(int argc, char **argv);
int entry(void) {
    int rc;
    if (!unpack(PROGRAM_NAME, args)) error("argument list too long");
    rc = program(arg_count, words);
    flush();
    return rc;
}
#else
/* Adaptateur pour les programmes qui préfèrent main(argc, argv).
 * Le shell a déjà aplati les arguments. Les espaces séparent les mots.
 * Le nom est fourni par l'exécutable pour cette première ABI. */
#ifndef PROGRAM_NAME
#error PROGRAM_NAME requis
#endif
#ifndef MAX_ARGS
#define MAX_ARGS 17
#endif
static char *argv[MAX_ARGS+1];
static int program(int argc, char **argv);
int entry(void) {
    char *p=args;
    int argc=1,rc;
    argv[0]=PROGRAM_NAME;
    while(*p) {
        while(*p==' ')p++;
        if(!*p)break;
        if(argc==MAX_ARGS)error("ARG LIMIT");
        argv[argc++]=p;
        p=split(p);
    }
    argv[argc]=0;
    rc=program(argc,argv);
    flush();
    return rc;
}
#endif
