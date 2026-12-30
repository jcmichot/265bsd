/* Pass 1: bounded fixed-form lexer; emits a versioned token file.
 * This is the first integer-oriented subset of the V7 lexical contract.
 * No literals of unsupported types are silently converted. Original V7
 * lexer remains in upstream/V7 for progressive feature porting. */
#include "cards.h"
#include "v7tokens.h"
#include "passio.h"
#ifdef F77_OVERLAY
#include "brk32.h"
#endif

#define MAX_CARDS 20
#define STMT_MAX (MAX_CARDS*F77_BODY)
static PassInput f77_input;
static PassOutput f77_output;
static F77Card f77_card;
static char f77_statement[STMT_MAX+1];
static unsigned int f77_used;
static unsigned char f77_cards;
static unsigned long f77_label;

/* The overlay is loaded once by the resident driver; data stays resident. */
#ifdef F77_OVERLAY
#pragma code-name ("OV0")
#endif
static int token(unsigned char code,const char *p,unsigned char len)
{
    return out_byte(&f77_output,code) && out_byte(&f77_output,len) && out_bytes(&f77_output,p,len);
}
static int letter(char c){return c>='A'&&c<='Z';}
static int digit(char c){return c>='0'&&c<='9';}
static int keyword(const char *p,const char *key)
{
    unsigned char n=(unsigned char)strlen(key);
    return strncmp(p,key,n)==0;
}
/* Executable statement prefix, also used after a logical IF.
 * Fortran keywords are not reserved: an equals sign at the top level
 * still indicates assignment. */
/* Ignore equals signs inside character constants. */
static int has_equals(const char *p)
{
    unsigned char quote=0;
    for(;*p;p++){
        if(*p==39)quote=!quote;
        else if(*p=='='&&!quote)return 1;
    }
    return 0;
}
static unsigned char goto_kind(const char *p)
{
    return *p=='('?SCOMPGOTO:digit(*p)?SGOTO:SASGOTO;
}
static unsigned char exec_kind(const char *p,unsigned int *len)
{
    *len=0;
    if(has_equals(p))return SLET;
    if(keyword(p,"GOTO")){*len=4;return goto_kind(p+4);}
    if(keyword(p,"CALL")){*len=4;return SCALL;}
    if(keyword(p,"PRINT")){*len=5;return SPRINT;}
    if(keyword(p,"ASSIGN")&&digit(p[6])){*len=6;return SASSIGN;}
    if(!strcmp(p,"RETURN")){*len=6;return SRETURN;}
    if(keyword(p,"STOP")){*len=4;return SSTOP;}
    if(!strcmp(p,"CONTINUE")){*len=8;return SCONTINUE;}
    return 0;
}
static int statement_tokens(void)
{
    char labeltext[5],*p,*start;
    unsigned char i,k,kind,tailkind=0;
    unsigned int tail_len=0;
    unsigned int len;
    char *tail=0;
    unsigned char depth=0;
    unsigned long value=f77_label;
    for(i=5;i>0;){labeltext[--i]='0'+(char)(value%10UL);value/=10UL;}
    if(!token(SLABEL,labeltext,5))return 0;
    f77_statement[f77_used]=0;
    p=f77_statement;
    /* V7 first emits a statement-kind token, then remaining lexical tokens.
     * Fixed form ignores spaces outside strings. Assignment takes precedence
     * over keyword prefixes (Fortran has no reserved identifiers). */
    if(keyword(p,"DO")&&digit(p[2])&&has_equals(p)&&strchr(p,',')){k=SDO;len=2;}
    else if(keyword(p,"IF(")||keyword(p,"ELSEIF(")){
        len=keyword(p,"ELSEIF(")?6:2;
        tail=p+len;
        do { if(*tail=='(')++depth; if(*tail==')')--depth; ++tail; } while(*tail&&depth);
        if(depth)return 0;
        if(*tail=='='){k=SLET;len=0;tail=0;}
        else if(!strcmp(tail,"THEN")){k=len==6?SELSEIF:SLOGIF;tailkind=STHEN;tail_len=4;}
        else if(len==6)return 0;
        else if(digit(*tail)){k=SARITHIF;tail=0;}
        else {k=SLOGIF;tailkind=exec_kind(tail,&tail_len);if(!tailkind)return 0;}
    }
    else if(keyword(p,"PARAMETER(")){k=SPARAM;len=9;}
    else if(keyword(p,"FORMAT(")){k=SFORMAT;len=6;}
    else if(keyword(p,"OPEN(")){k=SOPEN;len=4;}
    else if(keyword(p,"CLOSE(")){k=SCLOSE;len=5;}
    else if(keyword(p,"READ(")||keyword(p,"READ*")||(keyword(p,"READ")&&digit(p[4]))){k=SREAD;len=4;}
    else if(keyword(p,"WRITE(")){k=SWRITE;len=5;}
    else if(keyword(p,"REWIND")&&(digit(p[6])||p[6]=='(')){k=SREWIND;len=6;}
    else if(keyword(p,"BACKSPACE")&&(digit(p[9])||p[9]=='(')){k=SBACKSPACE;len=9;}
    else if(keyword(p,"ENDFILE")&&(digit(p[7])||p[7]=='(')){k=SENDFILE;len=7;}
    else if(has_equals(p)){k=SLET;len=0;}
    else if(keyword(p,"CHARACTER")){k=SCHARACTER;len=9;}
    else if(keyword(p,"COMPLEX")){k=SCOMPLEX;len=7;}
    else if(keyword(p,"BLOCKDATA")){k=SBLOCK;len=9;}
    else if(keyword(p,"DIMENSION")){k=SDIMENSION;len=9;}
    else if(keyword(p,"IMPLICIT")){k=SIMPLICIT;len=8;}
    else if(keyword(p,"DATA")){k=SDATA;len=4;}
    else if(keyword(p,"COMMON")){k=SCOMMON;len=6;}
    else if(keyword(p,"SAVE")){k=SSAVE;len=4;}
    else if(keyword(p,"EQUIVALENCE")){k=SEQUIV;len=11;}
    else if(keyword(p,"PROGRAM")){k=SPROGRAM;len=7;}
    else if(keyword(p,"INTEGER")){k=SINTEGER;len=7;}
    else if(keyword(p,"DOUBLEPRECISION")){k=SDOUBLE;len=15;}
    else if(keyword(p,"REAL")){k=SREAL;len=4;}
    else if(keyword(p,"FUNCTION")){k=SFUNCTION;len=8;}
    else if(keyword(p,"LOGICAL")){k=SLOGICAL;len=7;}
    else if(keyword(p,"CONTINUE")&&f77_used==8){k=SCONTINUE;len=8;}
    else if(!strcmp(p,"ENDIF")){k=SENDIF;len=5;}
    else if(!strcmp(p,"ELSE")){k=SELSE;len=4;}
    else if(keyword(p,"SUBROUTINE")){k=SSUBROUTINE;len=10;}
    else if(keyword(p,"CALL")){k=SCALL;len=4;}
    else if(!strcmp(p,"RETURN")){k=SRETURN;len=6;}
    else if(keyword(p,"END")&&f77_used==3){k=SEND;len=3;}
    else if(keyword(p,"STOP")){k=SSTOP;len=4;}
    else if(keyword(p,"GOTO")){k=goto_kind(p+4);len=4;}
    else if(keyword(p,"ASSIGN")&&digit(p[6])){k=SASSIGN;len=6;}
    else if(keyword(p,"PRINT")){k=SPRINT;len=5;}
    else return 0;
    if(!token(k,"",0))return 0;
    p+=len;kind=k;
    /* Typed FUNCTION header: emit the type and FUNCTION separately. */
    if(k==SINTEGER&&keyword(p,"*2FUNCTION")){
        if(!token(SSTAR,"",0)||!token(SICON,"2",1))return 0;
        p+=2;
    }
    if((k==SINTEGER||k==SREAL||k==SDOUBLE||k==SLOGICAL)&&keyword(p,"FUNCTION")){
        if(!token(SFUNCTION,"",0))return 0;
        p+=8;
    }
    while(*p){
        if(p==tail){
            if(!token(tailkind,"",0))return 0;
            p+=tail_len;kind=tailkind;tail=0;
            continue;
        }
        start=p;
        if(letter(*p)){
            if(kind==SASSIGN&&keyword(p,"TO")){
                if(!token(STO,"",0))return 0;
                p+=2;kind=0;continue;
            }
            if(kind==SIMPLICIT){
                if(keyword(p,"INTEGER(")){k=SINTEGER;len=7;}
                else if(keyword(p,"LOGICAL(")){k=SLOGICAL;len=7;}
                else if(keyword(p,"REAL(")){k=SREAL;len=4;}
                else if(keyword(p,"DOUBLEPRECISION(")){k=SDOUBLE;len=15;}
                else len=0;
                if(len){if(!token(k,"",0))return 0;p+=len;continue;}
            }
            while(letter(*p)||digit(*p))++p;
            len=(unsigned int)(p-start);
            if(len>6)return 0;
            k=SNAME;
            if(!token(k,start,(unsigned char)len))return 0;
            continue;
        }
        if(digit(*p)||(*p=='.'&&digit(p[1]))){
            k=SICON;
            while(digit(*p))++p;
            if(*p=='.'&&(!letter(p[1])||
                ((p[1]=='E'||p[1]=='D')&&(digit(p[2])||p[2]=='+'||p[2]=='-')))){
                k=SRCON;++p;while(digit(*p))++p;
            }
            if(*p=='E'||*p=='D'){
                k=*p=='D'?SDCON:SRCON;++p;
                if(*p=='+'||*p=='-')++p;
                if(!digit(*p))return 0;
                while(digit(*p))++p;
            }
            len=(unsigned int)(p-start);
            if(len>10||!token(k,start,(unsigned char)len))return 0;
            continue;
        }
        /* A string is a sequence of small numeric tokens, not a
         * variable-size lexer record. The type pass consumes it. */
        if(*p==39){
            char digits[3];
            unsigned char ch=0,n=0;
            ++p;
            if(!token(SHOLLERITH,"",0)||!token(SLPAR,"",0))return 0;
            while(*p){
                ch=*p++;
                if(ch==39){if(*p!=39)break;++p;}
                if(n++&&!token(SCOMMA,"",0))return 0;
                digits[0]='0'+ch/100;digits[1]='0'+ch/10%10;digits[2]='0'+ch%10;
                if(!token(SICON,digits,3))return 0;
            }
            if(ch!=39||!token(SRPAR,"",0))return 0;
            continue;
        }
        switch(*p++){
        case '.':
            if(keyword(p,"TRUE.")){k=STRUE;p+=5;break;}
            if(keyword(p,"FALSE.")){k=SFALSE;p+=6;break;}
            if(keyword(p,"AND.")){k=SAND;p+=4;break;}
            if(keyword(p,"OR.")){k=SOR;p+=3;break;}
            if(keyword(p,"NOT.")){k=SNOT;p+=4;break;}
            if(keyword(p,"EQV.")){k=SEQV;p+=4;break;}
            if(keyword(p,"NEQV.")){k=SNEQV;p+=5;break;}
            if(keyword(p,"EQ."))k=SEQ;
            else if(keyword(p,"NE."))k=SNE;
            else if(keyword(p,"LT."))k=SLT;
            else if(keyword(p,"LE."))k=SLE;
            else if(keyword(p,"GT."))k=SGT;
            else if(keyword(p,"GE."))k=SGE;
            else return 0;
            p+=3;break;
        case '=': k=SEQUALS;break;
        case '+': k=SPLUS;break;
        case '-': k=SMINUS;break;
        case '*': k=SSTAR;if(*p=='*'){++p;k=SPOWER;}break;
        case '/': k=SSLASH;if(*p=='/'){++p;k=SCONCAT;}break;
        case '(': k=SLPAR;break;
        case ')': k=SRPAR;break;
        case ',': k=SCOMMA;break;
        case ':': k=SCOLON;break;
        default: return 0;
        }
        if(!token(k,"",0))return 0;
    }
    return token(SEOS,"",0);
}

static int lex_file(void)
{
    int kind;
    unsigned char i;
    char c;
    unsigned char quote=0;
    f77_used=0;f77_cards=0;f77_label=0;
    f77_card_init(&f77_card);
    if(!out_bytes(&f77_output,"F7T1",4))return 0;
    while((kind=f77_card_next(&f77_card,in_byte,&f77_input))>0){
        if(kind==F77_INITIAL){
            if(f77_cards&&(quote||!statement_tokens()))return 0;
            f77_cards=0;f77_used=0;f77_label=f77_card.label;quote=0;
        }
        if(++f77_cards>MAX_CARDS)return 0;
        for(i=0;i<F77_BODY;++i){
            c=f77_card.body[i];
            if(c==39)quote=!quote;
            if(c==' '&&!quote)continue;
            if(!quote&&c>='a'&&c<='z')c-='a'-'A';
            if(f77_used==STMT_MAX)return 0;
            f77_statement[f77_used++]=c;
        }
    }
    if(kind<0)return 0;
    if(f77_cards&&(quote||!statement_tokens()))return 0;
    return token(0,"",0);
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
    if(overlay(0))return pass_error("f77lex: overlay load failed");
#endif
#ifdef NATIVE_PIPE
    char route=0;
    if(argc==4 && (argv[argc-1][0]=='+'||argv[argc-1][0]=='=')&&!argv[argc-1][1])
        route=argv[--argc][0];
#endif
    if(argc!=3)return pass_error("usage: f77lex source.f tokens");
    if(!in_open(&f77_input,argv[1]))return pass_error("f77lex: input");
    if(!out_open(&f77_output,argv[2])){in_close(&f77_input);return pass_error("f77lex: output exists or unavailable");}
    ok=lex_file();
    in_close(&f77_input);
    if(!out_end(&f77_output,ok))return pass_error("f77lex: unsupported source or spool error");
    pass_ok("F77LEX OK");
#ifdef NATIVE_PIPE
    if(route){
        return next_pass("/lib/f77skip","-scan 0");
    }
#endif
    return 0;
}
