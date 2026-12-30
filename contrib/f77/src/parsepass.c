/* Pass 2: original V7 LALR grammar, no semantic actions yet.
 * Packed signed table words are read sequentially from V7 once.
 * A shift/reduce trace is the intermediate input to a future semantic pass.
 * Parser uses no pointers from upstream yacc's generated semantic union. */
#include "passio.h"
#ifdef F77_OVERLAY
#include "brk32.h"
#endif
#include "lrtables.h"
#include "v7tokens.h"
#include "lrtables_packed.h"
#ifdef F77_X80
#include "fastalloc.h"
static unsigned char *grammar;
#else
static unsigned char grammar[F77_PACKED_BYTES];
#endif

#define STACK_MAX 256
static PassInput f77_tokens,f77_table;
static PassOutput f77_trace;
static unsigned int f77_stack[STACK_MAX];
static unsigned int f77_depth;
static int f77_table_error;

/* Random accesses stay in MAIN after a single sequential V7 read.
 * Widths (4..11 bits) and signed biases are generated from V7 tables. */
static int lr(unsigned char table,unsigned int index)
{
    const PackedTable *t=grammar_tables+table;
    unsigned int bit,p,word;
    unsigned char shift;
    if(index>=t->count){f77_table_error=1;return 0;}
    bit=index*t->width;
    p=t->offset+(bit>>3);
    shift=(unsigned char)(bit&7);
    word=((unsigned int)grammar[p]|((unsigned int)grammar[p+1]<<8))>>shift;
    if(shift+t->width>16)word|=(unsigned int)grammar[p+2]<<(16-shift);
    return (int)(word&t->mask)+t->bias;
}
#define LR(name,index) lr(P_##name,index)

static int gettoken(void)
{
    int code=in_byte(&f77_tokens),len=in_byte(&f77_tokens),c,i;
    /* The current lexer emits payloads only for these three kinds.
     * Reject inconsistent or truncated records rather than silently
     * parsing a corrupted intermediate. Extend with the lexer. */
    if(code<0||code>95||len<0)return -1;
    if(code==0){
        if(len || in_byte(&f77_tokens)!=-1)return -1;
        return 0;
    }
    if(code==SLABEL){if(len!=5)return -1;}
    else if(code==SNAME){if(len<1||len>6)return -1;}
    else if(code==SICON||code==SRCON||code==SDCON){if(len<1||len>10)return -1;}
    else if(len)return -1;
    for(i=0;i<len;++i){
        c=in_byte(&f77_tokens);
        if(c<0)return -1;
        if(code==SNAME && ((c>='A'&&c<='Z')||(i==1&&c=='$')))continue;
        if((code==SRCON||code==SDCON)&&(c=='.'||c=='E'||c=='D'||c=='+'||c=='-')){}
        else if((code==SNAME&&i==0)||c<'0'||c>'9')return -1;
    }
    return code;
}
static int event(unsigned char kind,unsigned int number)
{
    return out_byte(&f77_trace,kind)&&out_byte(&f77_trace,(unsigned char)number)&&out_byte(&f77_trace,(unsigned char)(number>>8));
}
static int push(int state)
{
    if(state<0||(unsigned int)state>=YYDEFRED_COUNT||f77_depth+1>=STACK_MAX)return 0;
    f77_stack[++f77_depth]=(unsigned int)state;
    return 1;
}
static int lr_index(int base,int key)
{
    long index;
    if(!base)return -1;
    index=(long)base+key;
    if(index<0||index>YYTABLESIZE)return -1;
    if(LR(YYCHECK,(unsigned int)index)!=key)return -1;
    return (int)index;
}
#ifdef F77_OVERLAY
#pragma code-name ("OV0")
#endif
static int parse(void)
{
    int state,look=-1,rule,index,rhs,lhs,next,i;
    char magic[4];
    f77_depth=0;f77_stack[0]=0;f77_table_error=0;
#ifndef F77_BRKSTREAM
    if(f77_table.size!=F77_PACKED_BYTES)return 0;
#endif
    for(index=0;index<(int)F77_PACKED_BYTES;index+=512){
        i=F77_PACKED_BYTES-index;
        if(i>512)i=512;
        if(!in_read_at(&f77_table,index,grammar+index,i))return 0;
    }
#ifdef F77_BRKSTREAM
    { unsigned char extra;
      if(b32read_some(f77_table.fd,&extra,1)!=0)return 0; }
#endif
    if(memcmp(grammar,"F7L2",4))return 0;
    for(i=0;i<4;i++){state=in_byte(&f77_tokens);if(state<0)return 0;magic[i]=(char)state;}
    if(memcmp(magic,"F7T1",4)||!out_bytes(&f77_trace,"F7R1",4))return 0;
    for(;;){
        state=f77_stack[f77_depth];
        rule=LR(YYDEFRED,state);
        if(f77_table_error)return 0;
        if(!rule){
            if(look<0){look=gettoken();if(look<0)return 0;}
            index=lr_index(LR(YYSINDEX,state),look);
            if(f77_table_error)return 0;
            if(index>=0){
                next=LR(YYTABLE,index);
                if(f77_table_error||!push(next)||!event('S',(unsigned int)look))return 0;
                look=-1;
                continue;
            }
            index=lr_index(LR(YYRINDEX,state),look);
            if(f77_table_error||index<0)return 0;
            rule=LR(YYTABLE,index);
        }
        if(f77_table_error||rule<=0||(unsigned int)rule>=YYLEN_COUNT)return 0;
        rhs=LR(YYLEN,rule);
        lhs=LR(YYLHS,rule);
        if(f77_table_error||rhs<0||(unsigned int)rhs>f77_depth||lhs<0||(unsigned int)lhs>=YYDGOTO_COUNT)return 0;
        if(!event('R',(unsigned int)rule))return 0;
        f77_depth-=(unsigned int)rhs;
        state=f77_stack[f77_depth];
        if(state==0&&lhs==0){
            if(!push(YYFINAL))return 0;
            if(look<0)look=gettoken();
            if(look<0)return 0;
            if(look==0)return event('E',0);
            continue;
        }
        index=lr_index(LR(YYGINDEX,lhs),state);
        if(f77_table_error)return 0;
        if(index>=0)next=LR(YYTABLE,index);
        else next=LR(YYDGOTO,lhs);
        if(f77_table_error||!push(next))return 0;
    }
}
#ifdef F77_OVERLAY
#pragma code-name ("CODE")
#endif
#if defined(F77_X80) || defined(F77_BRK32)
int program(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
    int ok;
#ifdef F77_OVERLAY
    if(overlay(0))return pass_error("f77parse: overlay load failed");
#endif
#ifdef NATIVE_PIPE
    char route=0;
    if(argc==5 && (argv[argc-1][0]=='+'||argv[argc-1][0]=='=')&&!argv[argc-1][1])
        route=argv[--argc][0];
#endif
    if(argc!=4)return pass_error("usage: f77parse tokens table trace");
    if(!in_open(&f77_tokens,argv[1]))return pass_error("f77parse: input");
    if(!in_open(&f77_table,argv[2])){in_close(&f77_tokens);return pass_error("f77parse: table");}
    if(!out_open(&f77_trace,argv[3])){in_close(&f77_tokens);in_close(&f77_table);return pass_error("f77parse: output exists or unavailable");}
#ifdef F77_X80
    fastinit();
    grammar=fastalloc(F77_PACKED_BYTES);
    ok=grammar!=0&&parse();
#else
    ok=parse();
#endif
    in_close(&f77_tokens);in_close(&f77_table);
    if(!out_end(&f77_trace,ok))return pass_error("f77parse: syntax, table, stack or spool error");
    pass_ok("F77PARSE OK");
#ifdef NATIVE_PIPE
    if(route){
        if(route=='=')return next_pass("/lib/f77sem",JOB "t " JOB "r " JOB "s =");
        return next_pass("/lib/f77sem",!strcmp(argv[1],JOB "m") ?
            JOB "m " JOB "r " JOB "s +" : JOB "t " JOB "r " JOB "s +");
    }
#endif
    return 0;
}
