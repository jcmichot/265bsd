/* V7 join.c. Rewind the second input for duplicate keys using BRK 19.
 * A buffered reader tracks the logical offset separately from the fd. */
#define PROGRAM_NAME "join"
#include "v7stream.h"
#define FIELDS 20
extern u8 seekfd(void);
static char buf[2][384],*field[2][FIELDS],previous[384];
static u8 key[2],length[2],show,format[40],columns;
static char sep=' ',*empty="";
static u32 position;

static char *value(u8 side,u8 index){
    return index<length[side]?field[side][index]:"";
}
static char *joinKey(u8 side){return value(side,key[side]);}
static u8 input(u8 side){
    char *p=buf[side];
    u8 n=0;
    length[side]=0;
    if(!readline7(side?&right:&left,p,sizeof(buf[0])))return 0;
    if(side)position+=strlen(p)+1;
    while(*p){
        if(sep==' '){
            while(*p==' '||*p==9)p++;
            if(!*p)break;
        }
        if(n==FIELDS)error("join: field limit");
        field[side][n++]=p;
        while(*p&&*p!=sep&&(sep!=' '||*p!=9))p++;
        if(*p)*p++=0;
    }
    length[side]=n;
    return 1;
}
static void emitRow(u8 present){
    u8 i,j;
    char *s;
    if(columns){
        for(i=0;i<columns;i++){
            if(i)emit(sep);
            j=format[i]>>5;
            s=(present&(1<<j))?value(j,format[i]&31):"";
            text(*s?s:empty);
        }
    }else{
        text(joinKey((present&1)?0:1));
        for(j=0;j<2;j++)if(present&(1<<j)){
            for(i=0;i<length[j];i++)if(i!=key[j]){
                emit(sep);text(field[j][i]);
            }
        }
    }
    emit(10);
}
static u8 fieldno(char *s){
    int i=atoi(s);
    if(i<1||i>FIELDS)error("join: invalid field");
    return i-1;
}
static int program(int ac,char **av){
    u8 i=1,a,b,k;
    int order;
    u32 start=0,group=0;
    char *p;
    while(i<ac&&av[i][0]=='-'&&av[i][1]){
        p=av[i++]+1;
        switch(*p){
        case 'a':show=p[1]=='1'?1:p[1]=='2'?2:3;break;
        case 't':if(!p[1])error("join: separator required");sep=p[1];break;
        case 'e':if(i==ac)error("join: replacement required");empty=av[i++];break;
        case 'o':
            while(i<ac-2&&av[i][1]=='.'){
                p=av[i++];
                if(columns==40||(*p!='1'&&*p!='2'))error("join: output list");
                format[columns++]=(*p-'1')*32+fieldno(p+2);
            }
            break;
        case 'j':
            if(i==ac)error("join: field required");
            k=fieldno(av[i++]);
            if(p[1]!='2')key[0]=k;
            if(p[1]!='1')key[1]=k;
            break;
        default:error("join: bad option");
        }
    }
    if(ac-i!=2||!strcmp(av[i+1],"-"))error("usage: join [options] file1 file2");
    attach(&left,av[i]);attach(&right,av[i+1]);
    a=input(0);b=input(1);
    while(a||b){
        order=!a?1:!b?-1:strcmp(joinKey(0),joinKey(1));
        if(order<0){
            if(show&1)emitRow(1);
            a=input(0);
        }else if(order>0){
            if(show&2)emitRow(2);
            start=position;b=input(1);
        }else{
            group=start;
            strcpy(previous,joinKey(0));
            do{
                emitRow(3);
                start=position;b=input(1);
            }while(b&&!strcmp(previous,joinKey(1)));
            a=input(0);
            if(a&&!strcmp(previous,joinKey(0))){
                FD=right.fd;*(u32*)BUF=group;
                if(seekfd())error("join: seek failed");
                right.at=right.end=0;
                start=position=group;b=input(1);
            }
        }
    }
    return 0;
}
