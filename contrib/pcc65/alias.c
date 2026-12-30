#include <stdio.h>
typedef union { unsigned word; char b[2]; } Pair;
typedef Pair Copy;
main()
{
    typedef unsigned int Word;
    Copy v;
    Word i;
    i=60000;
    v.word=513;
    printf("%d %d %d %u\n",sizeof(Pair),v.b[0],v.b[1],i/3);
}
