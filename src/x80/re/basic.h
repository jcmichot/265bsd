/* V7 grep and sed use the same bytecode. Supply the delimiters and
 * match state that the script compiler normally keeps for sed. */
#include "ops.h"
#define NBRA 9
#define ESIZE 256
#define CGMES "syntax error"
#define badp ((char*)0)
static char *cp,*reend,seof,*linebuf;
static char *braslist[NBRA],*braelist[NBRA],*loc1,*loc2,*locs;
static u8 numbra;
static const u8 bittab[]={1,2,4,8,16,32,64,128};
static int advance(char *,char *);
#include "compare.h"
#include "compile.h"
#include "match.h"
static char code[ESIZE],source[ESIZE+2];
static void prepare(char *s){
    u16 n=strlen(s);
    if(n>=ESIZE||strchr(s,1))die("bad pattern");
    memset(code,0,sizeof(code));
    code[1]=CEOF;
    cp=strcpy(source,s);
    source[n]=seof=1;
    source[n+1]=0;
    reend=code+ESIZE;
    if(!compile(code))die(CGMES);
}
static u8 accepts(char *s){
    linebuf=s;
    return match(code,0);
}
