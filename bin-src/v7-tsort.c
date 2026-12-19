/* V7 tsort.c predecessor scan with bounded storage and stable input order.
 * A self pair registers a vertex. Repeated edges do not affect ordering. */
#define PROGRAM_NAME "tsort"
#include "v7stream.h"
#define VERTICES 80
static char names[1600],*label[VERTICES];
static u8 edges[VERTICES][10],live[VERTICES],nodes;
static unsigned end;
static int token(void){
    int c;
    u8 i;
    char *start=names+end;
    while((c=nextbyte(&left))>=0&&c<=32){}
    if(c<0)return -1;
    do{
        if(end>=sizeof(names)-1)error("tsort: name space exhausted");
        names[end++]=c;
    }while((c=nextbyte(&left))>32);
    names[end++]=0;
    for(i=0;i<nodes;i++)if(!strcmp(start,label[i])){
        end=start-names;return i;
    }
    if(nodes==VERTICES)error("tsort: too many vertices");
    label[nodes]=start;live[nodes]=1;return nodes++;
}
static u8 pred(u8 i){
    u8 j;
    for(j=0;j<nodes;j++)if(live[j]&&(edges[i][j>>3]&(1<<(j&7))))return j;
    return nodes;
}
static int program(int ac,char **av){
    int a,b;
    u8 i,j,k,remaining;
    if(ac>2)error("usage: tsort [file]");
    attach(&left,ac==2?av[1]:"-");
    while((a=token())>=0){
        b=token();
        if(b<0)error("tsort: odd data");
        if(a!=b)edges[b][a>>3]|=1<<(a&7);
    }
    remaining=nodes;
    while(remaining--){
        for(i=0;i<nodes;i++)if(live[i]&&pred(i)==nodes)break;
        if(i==nodes){
            for(i=0;!live[i];i++){}
            while(live[i]==1){live[i]=2;i=pred(i);}
            puts65("tsort: cycle in reverse order");
            j=i;do{puts65(label[j]);j=pred(j);}while(j!=i);
            for(k=0;k<nodes;k++)if(live[k])live[k]=1;
        }
        puts65(label[i]);live[i]=0;
    }
    return 0;
}
