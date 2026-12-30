/* Decimal-string conversion for the GNU printf builtin on cc65.
 * Keep decimal input exact through rounding. No host floating point.
 * Bound the fields before arithmetic so an invalid format cannot wrap
 * a 16-bit index. Hex floats, NaN and infinity are not supported. */
#include <stdio.h>
#include <string.h>
#define LIMIT 96
static int number(const char **cursor){
    int n=0;
    while(**cursor>='0'&&**cursor<='9'){
        if(n>LIMIT)return -1;
        n=n*10+*(*cursor)++-'0';
    }
    return n;
}
static char digit(const char *digits,int n,int i){
    return i<0||i>=n?'0':digits[i];
}
int decimal_printf(const char *fmt,const char *s,int width,int precision){
    char digits[LIMIT+1],sign=0,c,mark;
    int dot=0,point=0,n=0,exponent=0,negative=0,have=0;
    int left=0,zero=0,alt=0,general,scientific,keep,k,i,places;
    int pad,total,expdigits,abs_exp;
    if(*fmt++!='%')return -1;
    while(*fmt&&strchr("-+ #0",*fmt)){
        switch(*fmt++){
            case '-':left=1;break;
            case '+':sign='+';break;
            case ' ':if(!sign)sign=' ';break;
            case '#':alt=1;break;
            case '0':zero=1;break;
        }
    }
    if(*fmt=='*'){
        fmt++;
        if(width < -LIMIT)return -1;
        if(width<0){left=1;width=-width;}
    }else width=number(&fmt);
    if(*fmt=='.'){
        fmt++;
        if(*fmt=='*')fmt++;
        else if((precision=number(&fmt))<0)return -1;
    }
    if(precision<0)precision=6;
    if(width<0||width>LIMIT||precision>LIMIT)return -1;
    c=*fmt;
    if(!c||!strchr("fFeEgG",c))return -1;
    general=c=='g'||c=='G';
    if(general&&!precision)precision=1;
    mark=c=='G'||c=='E'?'E':'e';
    if(!s||!*s)s="0";
    while(*s==' '||*s=='\t')s++;
    if(*s=='-'||*s=='+'){if(*s=='-')sign='-';s++;}
    while(*s){
        if(*s=='.'&&!dot){dot=1;s++;continue;}
        if(*s<'0'||*s>'9')break;
        if(n>=LIMIT)return -1;
        have=1;
        if(!dot)point++;
        if(!n&&*s=='0')point--;
        else digits[n++]=*s;
        if(point < -LIMIT)return -1;
        s++;
    }
    if(!have)return -1;
    if(*s=='e'||*s=='E'){
        s++;
        if(*s=='-'||*s=='+')negative=*s++=='-';
        if(*s<'0'||*s>'9')return -1;
        exponent=number(&s);
        if(exponent<0||exponent>LIMIT)return -1;
        point+=negative?-exponent:exponent;
    }
    if(*s)return -1;
    if(!n)point=1;
    keep=general?precision:(c=='e'||c=='E'?1:point)+precision;
    if(keep>=0&&keep<n){
        /* Round nearest, ties to an even final digit. */
        i=keep+1;
        while(i<n&&digits[i]=='0')i++;
        if(digits[keep]>'5'||(digits[keep]=='5'&&
           (i<n||(keep&&(digits[keep-1]&1))))){
            k=keep;
            while(k&&digits[k-1]=='9')digits[--k]='0';
            if(k)digits[k-1]++;
            else{digits[0]='1';point++;keep=1;}
        }
        n=keep;
    }else if(keep<0)n=0;
    if(!n)point=1;
    scientific=general?(point<=-4||point>precision):(c=='e'||c=='E');
    exponent=scientific?point-1:0;
    if(scientific)point=1;
    places=general?precision-point:precision;
    if(general&&!alt)
        while(places>0&&digit(digits,n,point+places-1)=='0')places--;
    abs_exp=exponent<0?-exponent:exponent;
    expdigits=abs_exp>=100?3:2;
    total=(sign!=0)+(point>0?point:1)+(places||alt)+places+
          (scientific?2+expdigits:0);
    pad=width-total;
    if(!left&&!zero)while(pad>0){putchar(' ');pad--;}
    if(sign)putchar(sign);
    if(!left)while(pad>0){putchar('0');pad--;}
    if(point<=0)putchar('0');
    for(i=0;i<point;i++)putchar(digit(digits,n,i));
    if(places||alt)putchar('.');
    for(i=0;i<places;i++)putchar(digit(digits,n,point+i));
    if(scientific){
        putchar(mark);putchar(exponent<0?'-':'+');
        if(expdigits==3)putchar('0'+abs_exp/100);
        putchar('0'+abs_exp/10%10);putchar('0'+abs_exp%10);
    }
    while(pad>0){putchar(' ');pad--;}
    return width>total?width:total;
}
