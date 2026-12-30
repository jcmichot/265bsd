/* Exemple compilé séparément et installé sur une copie de l'image. */
#include "io.h"
#define PROGRAM_NAME "args"
#include "argv.h"
static int program(int argc,char **values) {
    int i;
    for(i=0;i<argc;i++){
        number(i);emit('=');puts65(values[i]);
    }
    return 0;
}
