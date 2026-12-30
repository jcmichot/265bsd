/* Host-only oracle. Keep WIP14's independent single-pass predicates here
 * even if skippass.c changes. Read through stdio so the production V7
 * stream routines cannot mask a planner regression in this comparison. */
#include <stdio.h>
#include <string.h>
#include "v7tokens.h"

static FILE *input;
enum { IO, REL, CARGS, CHAR, INDEX, CPLX, CTL, SHARE, BOUND, MATH };
static int mathname(const char *s)
{
    return !strcmp(s,"SQRT")||!strcmp(s,"DSQRT")||!strcmp(s,"SIN")||
           !strcmp(s,"COS")||!strcmp(s,"EXP")||!strcmp(s,"ALOG");
}
static int type_decl(int k)
{
    return k==SINTEGER||k==SREAL||k==SDOUBLE||k==SLOGICAL;
}
/* Return 1 only when the complete stream proves no transformation needed.
 * For PRINT the direct single-name form is the only fast-path case.
 * The complex pass also validates CALL syntax; retain it for nontrivial
 * actual lists by tracking the expected name/comma/right-paren pattern. */
static int absent(int pass)
{
    unsigned int pos=0,kind=0,statement=0;
    unsigned char at_end=1,callstate=0;
    int c,n,i;
    char value[11];
    for(i=0;i<4;i++)if(fgetc(input)!="F7T1"[i])return 0;
    for(;;){
        c=fgetc(input);n=fgetc(input);
        if(c<0||c>95||n<0||n>10)return 0;
        for(i=0;i<n;i++){int b=fgetc(input);if(b<0)return 0;value[i]=b;}
        value[n]=0;
        if(!c)return !n&&!pos&&at_end&&fgetc(input)==-1;
        if(!pos){if(c!=SLABEL||n!=5)return 0;at_end=0;statement=0;kind=0;}
        if(pos==1){kind=c;callstate=0;}
        if(pass==IO){
            if(c==SFORMAT||c==SREAD||c==SWRITE||c==SOPEN||c==SCLOSE||
               c==SREWIND||c==SBACKSPACE||c==SENDFILE)return 0;
            if(kind==SPRINT&&pos>=2){
                if(pos==2&&c!=SSTAR)return 0;
                if(pos==3&&c!=SCOMMA)return 0;
                if(pos==4&&c!=SNAME&&c!=SICON&&c!=SRCON&&c!=SDCON)return 0;
                if(pos==5&&c!=SEOS)return 0;
                if(pos>5|| (c==SEOS&&pos!=5))return 0;
            }
        }else if(pass==REL){
            if(c==SCHARACTER||c==SHOLLERITH)return 0;
        }else if(pass==CARGS){
            if(c==SCHARACTER)return 0;
        }else if(pass==CHAR){
            if(c==SCHARACTER||c==SHOLLERITH||c==SNAMEEQ||
               (c==SNAME&&!strcmp(value,"INDEX")))return 0;
        }else if(pass==INDEX){
            if(c==SNAME&&!strcmp(value,"Z$IDX"))return 0;
        }else if(pass==CPLX){
            if(c==SCOMPLEX||c==SHOLLERITH)return 0;
            if((kind==SCALL||kind==SSUBROUTINE)&&pos>=3){
                if(pos==3){if(c!=SLPAR&&c!=SEOS)return 0;callstate=1;}
                else if(callstate==1){if(c!=SNAME&&c!=SRPAR)return 0;callstate=c==SNAME?2:3;}
                else if(callstate==2){if(c!=SCOMMA&&c!=SRPAR)return 0;callstate=c==SCOMMA?1:3;}
                else if(c!=SEOS)return 0;
            }
        }else if(pass==CTL){
            if(c==SARITHIF||c==SCOMPGOTO||c==SASSIGN||c==SASGOTO||c==SLOGIF)return 0;
        }else if(pass==SHARE){
            if(c==SCOMMON||c==SSAVE||c==SEQUIV||c==SBLOCK||c==SDATA)return 0;
        }else if(pass==BOUND){
            if(c==SDIMENSION||c==SCOLON||(type_decl(kind)&&c==SLPAR))return 0;
        }else if(pass==MATH){
            if(c==SNAME&&mathname(value))return 0;
        }
        if(c==SEOS){
            if(pos<2||n)return 0;
            at_end=kind==SEND;pos=0;
        }else{
            if(++pos>=416)return 0; /* defer oversized statements */
            statement+=n+3;
            if(statement>1536)return 0;
        }
    }
}

int main(int argc, char **argv)
{
    int pass;
    if (argc != 2 || !(input = fopen(argv[1], "rb")))
        return 2;
    for (pass = IO; pass <= MATH; ++pass) {
        rewind(input);
        putchar(absent(pass) ? 'S' : 'R');
        if (ferror(input))
            return 2;
    }
    putchar('\n');
    return fclose(input) ? 2 : 0;
}
