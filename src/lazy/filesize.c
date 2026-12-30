/* The console service has a short fixed pathname. Resolve through the
 * filesystem interface instead, also for the optional a.out summary. */
#include "lib.h"
int program(int argc, char **argv) {
    u16 ino,h[8];
    u8 i;
    if (argc!=2 && !(argc==3 && !strcmp(argv[1],"-A"))) {
        puts80("usage: size [-A] file");
        return 1;
    }
    ino=vol->find(argv[argc-1]);
    if (!ino) {
        puts80("FILE ERROR");
        return 1;
    }
    if (argc==2) dec80(vol->size(ino),1);
    else {
        if (vol->read(ino,0,h,sizeof(h))!=sizeof(h) || h[0]!=0407) {
            puts80("BAD A.OUT");
            return 1;
        }
        puts80("text data bss syms reloc");
        for (i=1;i<=6;i++) {
            if (i==5) continue;
            if (i>1) putchar(' ');
            dec80(h[i],1);
        }
    }
    putchar(10);
    return 0;
}
