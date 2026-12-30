/* Research Unix V7 arithmetic.c. Keep the triangular draw and give
 * operands that led to mistakes more weight in later problems. */
#include "game.h"
static u8 left[100],right[100],range;
static u16 rights,wrongs;
static u8 skrand(void){
    u16 t=rand()%range+rand()%range;
    return t<range?t:2*range-1-t;
}
static void score(void){
    say("Rights %d  Wrongs %d\n",rights,wrongs);
}
static void gameMain(int argc,char **argv){
    char *ops="+-",buf[32],op;
    int a,b,value,i,count;
    range=11;
    for(i=1;i<argc;i++){
        if(strchr("+-x/",argv[i][0]))ops=argv[i];
        else{
            value=atoi(argv[i]);
            if(value<1||value>99){puts80("Range 1..99");return;}
            range=value+1;
        }
    }
    count=strlen(ops);
    if(!count||strspn(ops,"+-x/")!=count){puts80("Use +-x/");return;}
    for(i=0;i<range;i++)left[i]=right[i]=i;
    for(;;){
        a=left[skrand()];b=right[skrand()];
        op=ops[rand()%count];
        value=a;
        switch(op){
        case '+':value=a+b;break;
        case '-':a+=b;break;
        case 'x':value=a*b;break;
        case '/':
            while(!b)b=right[rand()%range];
            a=a*b+rand()%b;
            break;
        }
        say("%d %c %d = ",a,(int)op,b);
        for(;;){
            answer(buf,sizeof(buf));
            if(*buf=='q'){score();return;}
            if(*buf&&strspn(buf,"0123456789")==strlen(buf)&&atoi(buf)==value)break;
            wrongs++;
            if(range<100){
                left[range]=(op=='-'||op=='/')?value:a;
                right[range++]=b;
            }
            outs("What? ");
        }
        puts80("Right!");
        if(++rights%20==0)score();
    }
}
