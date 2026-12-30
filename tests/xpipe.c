/* Exercise the normal X80 reader, including both V7 pipe spill areas.
 * The same object is linked twice so either side can be a classic command.
 */
#include "v7input.h"

static u8 block[73];  /* deliberately unaligned with the 512-byte spool */
static u8 pattern(unsigned at) {
    return (u8)(at ^ (at >> 8) ^ 0x5a);
}

static int verify(unsigned count, u8 relay, u8 mask) {
    int got, j;
    unsigned pos=0;
    if(!openInput(0) || *os->length!=count)return 1;
    while((got=readInput(block,sizeof(block)))>0) {
        for(j=0;j<got;j++,pos++) {
            if(block[j]!=(u8)(pattern(pos)^mask))return 2;
            if(relay)putchar(block[j]^0xff);
        }
    }
    if(got<0 || pos!=count)return 3;
    if(!relay)puts80("VERIFIED");
    return 0;
}

int program(int argc, char **argv) {
    unsigned i,n;
    if(argc==2) {
        switch(argv[1][0]) {
        case 't':
            outs("first\nsecond\n\n");
            return 0;
        case 's':
            if(*os->input || *os->capture)return 4;
            puts80("IDLE");
            return 0;
        case 'l':
            if(!openInput(0) || readInput(block,sizeof(block))!=6 ||
               memcmp(block,"words\n",6))return 5;
            puts80("WORDS OK");
            return 0;
        }
    }
    if(argc!=3)return 6;
    if(argv[1][0]=='a') {
        if(strlen(argv[2])!=128)return 7;
        for(i=0;i<128;i++)if(argv[2][i]!='A'+i%26)return 8;
        puts80("ARG OK");
        return 0;
    }
    n=atoi(argv[2]);
    switch(argv[1][0]) {
    case 'c':
        for(i=0;i<n;i++)putchar('A'+i%26);
        return 0;
    case 'w':
        for(i=0;i<n;i++)putchar(pattern(i));
        return 0;
    case 'r':
        return verify(n,1,0);
    case 'v':
        return verify(n,0,0);
    case 'x':
        return verify(n,0,0xff);
    }
    return 9;
}
