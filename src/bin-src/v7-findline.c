/* V7 look and fgrep with sequential reads and bounded pattern storage. */
#ifdef CMD_look
#define PROGRAM_NAME "look"
#else
#define PROGRAM_NAME "fgrep"
#endif
#include "v7stream.h"
static char row[512];
static u8 fold;
static char lower(char c){return fold&&c>='A'&&c<='Z'?c+32:c;}
#ifdef CMD_look
static u8 dict;
static char tab;
static char canon(char **s){
    char c;
    while((c=**s)!=0 && c!=tab){
        (*s)++;
        if(!dict||(c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z'))return lower(c);
    }
    return 0;
}
static u8 prefix(char *s,char *key){
    char c;
    while((c=canon(&key))!=0)if(c!=canon(&s))return 0;
    return 1;
}
static int program(int ac,char **av){
    u8 found=0;
    char *s;
    while(ac>1&&av[1][0]=='-'){
        s=av[1]+1;
        while(*s){
            switch(*s++){
                case 'd':dict=1;break;
                case 'f':fold=1;break;
                case 't':if(*s)tab=*s++;break;
                default:error("look: illegal flag");
            }
        }
        av++;ac--;
    }
    if(ac<2||ac>3)error("usage: look [-df] [-tx] word [file]");
    if(ac==2)fold=dict=1;
    attach(&left,ac==2?"/usr/dict/words":av[2]);
    while(readline7(&left,row,sizeof(row)))if(prefix(row,av[1])){puts65(row);found=1;}
    return !found;
}
#else
static char patterns[1024];
static u16 total;
static u8 blocks,exact,invert,count,lineno,list,silent,nohead;
static void add(char *s){
    u16 n=strlen(s)+1;
    if(n>sizeof(patterns)-total)error("fgrep: pattern limit");
    memcpy(patterns+total,s,n);total+=n;
}
static u8 matches(void){
    char *p,*s,*q,*r;
    for(p=patterns;p<patterns+total;p+=strlen(p)+1){
        s=row;
        do{
            r=s;q=p;
            while(*q && lower(*q)==lower(*r)){q++;r++;}
            if(!*q&&(!exact||!*r))return 1;
        }while(!exact&&*s++);
    }
    return 0;
}
static int program(int ac,char **av){
    char *p,*file;
    u8 i=1,found=0,multiple,explicit=0;
    u32 hits,n,offset;
    for(i=1;i<ac;i++)for(p=av[i];*p;p++)if(*p==31)*p=32;
    i=1;
    while(i<ac && av[i][0]=='-' && av[i][1]){
        p=av[i++]+1;
        if(!strcmp(p,"-"))break;
        while(*p)switch(*p++){
            case 'b':blocks=1;break;
            case 'i':fold=1;break;
            case 'v':invert=1;break;
            case 's':silent=1;break;
            case 'l':list=1;break;
            case 'h':nohead=1;break;
            case 'c':count=1;break;
            case 'x':exact=1;break;
            case 'n':lineno=1;break;
            case 'e':explicit=1;if(i==ac)error("fgrep: pattern required");add(av[i++]);break;
            case 'f':explicit=1;
                if(i==ac)error("fgrep: pattern file required");
                attach(&right,av[i++]);
                while(readline7(&right,row,sizeof(row)))add(row);
                finish(&right);break;
            default:error("usage: fgrep [-chilnsvx] [-e pattern] [-f file] [pattern] [file ...]");
        }
    }
    if(!explicit){if(i==ac)error("fgrep: pattern required");add(av[i++]);}
    multiple=ac-i>1&&!nohead;
    do{
        file=i<ac?av[i++]:"-";
        attach(&left,file);
        hits=n=offset=0;
        while(readline7(&left,row,sizeof(row))){
            n++;offset+=strlen(row)+1;
            if(matches()==invert)continue;
            hits++;found=1;
            if(count||silent)continue;
            if(list){puts65(file);break;}
            if(multiple){text(file);emit(':');}
            if(blocks){number((offset-1)/512);emit(58);}
            if(lineno){number(n);emit(':');}
            puts65(row);
        }
        if(count&&!silent){if(multiple){text(file);emit(':');}number(hits);emit(10);}
        finish(&left);
    }while(i<ac);
    return !found;
}
#endif
