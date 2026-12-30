/* BSD65: typed-by-production reduction nodes. Zero denotes an empty list.
 * Keep node indices independent of the host pointer width. */
#include <string.h>
#include <ctype.h>
#include <setjmp.h>
#ifdef HOST
#define PROC void
#include <stdio.h>
#include <stdlib.h>
typedef unsigned char u8;
typedef unsigned short u16;
static char src[65536];
#else
#include "target.h"
#endif
typedef struct { u8 op,l,r,extra; } Node;
#ifdef FLATIR
/* Identical wire layout: 256 four-byte records, then two control bytes.
 * Do arithmetic in bytes, independent of the native record size limit. */
#define IR ((char*)PCC_STATE)
#define IRROOT (*(char*)(PCC_STATE+0x400u))
#define IRMAGIC (*(char*)(PCC_STATE+0x401u))
static Node *nodeAt(index)
u8 index;
{return (Node*)(PCC_STATE+((u16)index<<2));}
#define NODE(i) (*nodeAt(i))
#else
#define IRROOT (IR->root)
#define IRMAGIC (IR->magic)
typedef struct {Node n[256];u8 root,magic;} PccTree;
#ifdef HOST
extern PccTree tree;
#define IR (&tree)
#else
#define IR ((PccTree*)PCC_STATE)
#endif
#ifdef HOST
#define NODE(i) (IR->n[i])
#else
/* Share address computation across the hundreds of IR accesses. */
static Node *nodeAt(index)
u8 index;
{return IR->n+index;}
#define NODE(i) (*nodeAt(i))
#endif
#endif
#define TOK(i) (src+NODE(i).l+((u16)256)*NODE(i).r)
#ifdef __PCC65__
static int errors[JMP_WORDS];
#else
static jmp_buf errors;
#endif
static PROC error65(s)
char *s;
{
#ifdef HOST
    fprintf(stderr,"pcc: %s\n",s);
#else
    outs("pcc: ");puts80(s);
#endif
    longjmp(errors,1);
}

#ifndef HOST
#define PAGE_ERROR error65
#include "pages.h"
#endif

/* The scanner already isolated an unsigned integer token. Accumulate
 * modulo one target word without pulling in the 32-bit host converter. */
static u16 wordValue(p)
char *p;
{
    u16 value=0;
    u8 base=10,digit;
    if(*p=='0'){
        base=8;
        ++p;
        if(*p=='x'||*p=='X'){base=16;++p;}
    }
    while(*p){
        digit=*p++;
        if(digit>='0'&&digit<='9')digit-='0';
        else if((digit|32)>='a'&&(digit|32)<='f')digit=(digit|32)-'a'+10;
        else break;
        if(digit>=base)error65("constant");
        value=value*base+digit;
    }
    return value;
}
