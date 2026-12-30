#include "lib.h"
int program(int argc, char **argv) {
    int i, status=0;
    if (argc<2) {
        puts80("usage: mkdir directory ...");
        return 1;
    }
    for (i=1;i<argc;i++) {
        char *name=argv[i];
        u8 exists=vol->find(name)!=0;
        if (!exists && *name && strlen(name)<=47 && vol->create(name,1)) continue;
        outs("mkdir: ");
        outs(name);
        puts80(exists?": File exists":": Cannot create directory");
        status=1;
    }
    return status;
}
