/* grep.c and egrep.y from Research Unix V7. Replace stdio with the
 * 265BSD VFS and staged pipes. See contrib/v7 and LICENSE-Caldera.txt. */
#include "../lib.h"
#include "engine.h"
static u8 bflag,lflag,nflag,cflag,vflag,hflag,sflag,yflag,xflag,nsucc;
static u16 nfile;
static u32 lnum,tln,position;
static char buf[1025],folded[1025],block[512],patterns[512];
static u16 used;
static u8 patternSet;

static void fold(char *s){
    for(;*s;s++)if(*s>='A'&&*s<='Z')*s+=32;
}
static void prefix(char *f){
    if(nfile>1&&hflag){outs(f);putchar(':');}
}
/* V7 succeed. A true return skips the remainder of this file. */
static u8 succeed(char *f){
    nsucc=1;
    if(sflag)return 0;
    if(cflag){tln++;return 0;}
    if(lflag){puts80(f);return 1;}
    prefix(f);
    if(bflag){dec80((position-1)>>9,0);putchar(':');}
    if(nflag){dec80(lnum,0);putchar(':');}
    puts80(buf);
    return 0;
}
static void addpattern(char *s){
    u16 n=strlen(s);
    if(used+n+2>sizeof(patterns))die("pattern limit");
    if(patternSet)patterns[used++]=10;
    patternSet=1;
    strcpy(patterns+used,s);
    used+=n;
}
static void loadpatterns(char *s){
    u16 ino=vol->find(s),n;
    if(!ino||vol->size(ino)>=sizeof(block))die("bad pattern file");
    n=vol->size(ino);
    if(!n)return;
    if(vol->read(ino,0,block,n)!=n)die("pattern read");
    if(n&&block[n-1]==10)n--;
    block[n]=0;
    addpattern(block);
}
static u8 selected(void){
    char *s=buf;
#ifndef EXTENDED
    char *p=patterns,*q;
    u8 hit;
#endif
    if(!patternSet)return 0;
    if(yflag){s=strcpy(folded,buf);fold(s);}
#ifdef EXTENDED
    return accepts(s);
#else
    /* Recompile only for the multi-pattern extension. */
    if(!strchr(patterns,10))
        return accepts(s)&&(!xflag||(loc1==s&&!*loc2));
    for(;;){
        q=strchr(p,10);
        if(q)*q=0;
        prepare(p);
        hit=accepts(s)&&(!xflag||(loc1==s&&!*loc2));
        if(q)*q=10;
        if(hit||!q)return hit;
        p=q+1;
    }
#endif
}
/* No staged input means interactive stdin, as in the sed adapter. */
static void consoleLines(char *f){
    u16 n=0;
    u8 c;
    for(;;){
        c=os->getkey();
        if(c==3)die("interrupted");
        if(c==4&&!n)return;
        if(c==8||c==127){if(n)n--;continue;}
        position++;
        if(c==10||c==13||c==4){
            buf[n]=0;n=0;lnum++;
            if(selected()!=vflag&&succeed(f))return;
            if(c==4)return;
        }else{
            if(n>=sizeof(buf)-1)die("line too long");
            buf[n++]=c;
        }
    }
}
static void executeFile(char *f){
    u16 ino=0,i,k,n=0;
    u32 total;
    char c;
    if(strcmp(f,"-")){
        ino=vol->find(f);
        if(!ino)die("cannot open input");
        total=vol->size(ino);
    }else total=*os->input?*os->length:0;
    lnum=tln=position=0;
    if(!ino&&!*os->input)consoleLines(f);
    while(position<total){
        k=total-position>512?512:total-position;
        if(ino){
            if(vol->read(ino,position,block,k)!=k)die("read error");
        }else if(total<=768||!position){
            if(total>768)k=256;
            memcpy(block,*os->input+(u16)position,k);
        }else if(!os->block(1,*os->swapBase+(*os->input==(u8*)0xa00?64:159)
                            +((position-256)>>9),block))die("pipe read");
        for(i=0;i<k;i++){
            c=block[i];position++;
            if(c!=10){
                if(n==sizeof(buf)-1)die("line too long");
                if(c)buf[n++]=c;
                if(position!=total)continue;
            }
            buf[n]=0;n=0;lnum++;
            if(selected()!=vflag&&succeed(f))return;
        }
    }
    if(cflag&&!sflag){prefix(f);dec80(tln,0);putchar(10);}
}
int program(int argc,char **argv){
    char *s,*v;
    u8 i,have=0;
    if(setjmp(failure)){
        outs(os->command);outs(": ");puts80(why);return 2;
    }
    hflag=1;
    for(i=1;i<argc;i++)
        for(s=argv[i];*s;s++)if(*s==31)*s=' ';
    for(i=1;i<argc;i++){
        s=argv[i];
        if(*s!='-'||!s[1])break;
        if(!strcmp(s,"--")){i++;break;}
        while(*++s)switch(*s){
        case 'y':case 'i':yflag=1;break;
        case 'h':hflag=0;break;
        case 's':sflag=1;break;
        case 'v':vflag=1;break;
        case 'b':bflag=1;break;
        case 'l':lflag=1;break;
        case 'c':cflag=1;break;
        case 'n':nflag=1;break;
        case 'x':xflag=1;break;
        case 'e':case 'f':
            v=s[1]?s+1:argv[++i];
            if(!v)die("missing argument");
            if(*s=='e')addpattern(v);else loadpatterns(v);
            have=1;
            goto nextopt;
        default:die("unknown flag");
        }
nextopt: ;
    }
    if(!have){
        if(i==argc)die("missing pattern");
        addpattern(argv[i++]);
    }
    if(yflag)fold(patterns);
#ifdef EXTENDED
    if(xflag){
        strcpy(buf,"^(");strcat(buf,patterns);strcat(buf,")$");
        prepare(buf);
    }else prepare(patterns);
#else
    /* Check every expression even if input is empty or the first wins. */
    s=patterns;
    do{
        v=strchr(s,10);
        if(v)*v=0;
        prepare(s);
        if(v){*v=10;s=v+1;}
    }while(v);
#endif
    nfile=argc-i;
    if(!nfile)executeFile("-");
    else while(i<argc)executeFile(argv[i++]);
    return !nsucc;
}
