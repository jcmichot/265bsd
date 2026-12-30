/*
 * UNIX shell — S. R. Bourne, Bell Telephone Laboratories.
 * Port partiel V7 pour 65C02. Adaptations de word.c, cmd.c, string.c,
 * xec.c. Copyright(C) Caldera International Inc. 2001-2002.
 * All rights reserved. Conditions dans LICENSE-Caldera.txt.
 *
 * Les pointeurs d'arbre V7 deviennent des indices sur 8 bits. Les chaînes
 * et l'arbre résident hors de l'overlay pendant l'exécution des programmes.
 */
#include "sys.h"
#include <stdlib.h>
#define NVARS 24
#define BG 14
#define ALT 15
#define ENDARM 16
#define RP 17
#define LP 18
#pragma code-name ("SH")
#pragma rodata-name ("SHR")
#define NWORDS 96
#define NNODES 48
#define COMMAND 1
#define TAND 2
#define TORF 3
#define TLST 4
#define TFIL 5
#define TIF 6
#define TFOR 7
#define TWH 8
#define TUN 9
#define SEMI 10
#define IN 11
#define OUT 12
#define APP 13
#define TOK typ[at]
#define ARG shellWords[at]
#include "bash/frame.h"
#pragma bss-name ("SHELLSTATE")
static Tree tree[NNODES];
/* Shared with the first 2464 bytes of the task table. No scheduler
 * pass may observe the parser image. See shellswap.inc. */
extern char script[1024],pool[1152],*shellWords[NWORDS];
extern u8 typ[NWORDS];
extern void runExternal(void);
extern u8 shellBusy;
extern void enableScript(void);
#pragma bss-name ("VARS")
char vars[NVARS][48];
#pragma bss-name ("BSS")
/* Each value owns a run of 48-byte cells. 2 marks a continuation. */
u8 attributes[NVARS];
#pragma bss-name ("SHELLSTATE")
static u8 at,nodes,err,depth,status;
static u16 budget;
static char *src,*dst;

static u8 eval(u8 node);

#pragma code-name ("SHX")
static u8 any(char c,const char *s) {
    char d;
    while((d=*s++)) if(d==c) return 1;
    return 0;
}
static u8 alpha(char c) {
    return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';
}
#pragma code-name ("SH")
#pragma code-name ("SHX")
static u8 slotOf(const char *s,u8 len){
    u8 i;
    for(i=0;i<NVARS;i++)
        if(attributes[i]!=2 && !strncmp(vars[i],s,len) && vars[i][len]=='=')break;
    return i;
}
static char *variable(const char *s,u8 len){
    u8 i=slotOf(s,len);
    return i==NVARS?0:vars[i]+len+1;
}
#pragma code-name ("SHX")
#pragma code-name ("SH")
static void releaseVar(u8 i){
    do{
        attributes[i]=0;vars[i][0]=0;
    }while(++i<23 && attributes[i]==2);
}
#pragma code-name ("SH")
static void setvar(char *s,u8 len,char *v){
    u8 i=slotOf(s,len),attr=0,k,start,run=0;
    u16 bytes=len+strlen(v)+2;
    if(!len || len>46 || bytes>160)goto bad;
    if(i<3 || i==23){
        if(bytes>48)goto bad;
        strcpy(vars[i]+len+1,v);return;
    }
    /* Locate free space before touching the previous binding. */
    for(k=3;k<23;k++){
        if(k==i || (!vars[k][0] && attributes[k]!=2) ||
           (k>i && attributes[k]==2 && run && k-run<=i))run++;
        else run=0;
        if(run*48u>=bytes){
            start=k+1-run;
            if(i<23){attr=attributes[i];releaseVar(i);}
            attributes[start]=attr;
            while(k>start)attributes[k--]=2;
            memcpy(vars[start],s,len);vars[start][len]='=';
            strcpy(vars[start]+len+1,v);
            return;
        }
    }
bad:
    err=1;
}
/* Sauvegarde des variables du groupe entre parenthèses. Trois blocs
 * auxiliaires sous $1000, distincts des zones de make et de Bash. */
#pragma code-name("SHX")
static void environment(u8 op){
    char *tail=(char*)vars+1024;
    char *buf=(char*)0x7100;
    auxblock(op,0,10,vars);
    auxblock(op,0,12,(char*)vars+512);
    if(op==2){memcpy(buf,tail,128);memcpy(buf+128,attributes,NVARS);}
    auxblock(op,0,14,buf);
    if(op==1){memcpy(tail,buf,128);memcpy(attributes,buf+128,NVARS);}
}
#pragma code-name("SH")
#include "extras.inc"
static u8 expanding;
/* Trouver la fermeture des substitutions en respectant les parenthèses. */
static char *closing(char *p,char close) {
    u8 level=0;
    for(;*p;p++){
        if(*p==close){if(!level)return p;level--;}
        else if(close==')'&&*p=='(')level++;
    }
    return p;
}
#include "out/pattern.inc"
/* Expand a pattern without pathname expansion. The high bit marks
 * quoted wildcard characters, which must stay literal on later calls. */
static char *trimPattern(char *v,char **cursor){
    char *start=*cursor,*end;
    u8 op=(*start=='%')?2:0;
    if(start[1]==*start){op++;start++;}
    end=strchr(++start,'}');
    if(!end){err=2;return 0;}
    *end=0;
    v=remove_pattern(v,start,op);
    *end='}';
    *cursor=end+1;
    return v;
}
static u8 expand(char *s,char *out) {
    char *p,*start,*v;
    u8 brace,wild=0;
    p=out;
    while(*s) {
        if(p-out>=154) {err=1;break;}
        if(*s=='*'||*s=='?')wild=1;
        if(*s=='`'||(*s=='$'&&s[1]=='(')) {
            char close=*s=='`'?'`':')';
            s+=close==')'?2:1;
            start=s;
            s=closing(s,close);
            if(!*s||s-start>154){err=1;break;}
            if(expanding){err=1;break;}
            *s=0;expanding=1;
            if(close==')'&&*start=='('&&s[-1]==')'){
                s[-1]=0;
                strcpy(capture,bash.mode && bashVersion[0]==50?"b2e ":"let ");
                expand(start+1,capture+4);
                s[-1]=')';
            } else expand(start,capture);
            expanding=0;*s++=close;
            if(err)return 0;
            v=subcommand(capture,strlen(capture));
            if(!v||p-out+strlen(v)>154){err=1;break;}
            while(*v)*p++=*v++;
            continue;
        }
        if(*s!='$') { *p++=*s++&127;continue; }
        s++;
        if(*s=='$'||*s=='!') {
            if(p-out>151){err=1;break;}
            if(*s=='$'||RTC->lastJob){
                utoa(*s=='$'?RTC->consolePid:RTC->lastJob,p,10);p+=strlen(p);
            }
            s++;continue;
        }
        if(*s=='?') {
            if(p-out>151){err=1;break;}
            utoa(status,p,10);p+=strlen(p);s++;continue;
        }
        if(*s=='@'||*s=='*') {
            u8 k;
            for(k=1;k<=argc;k++) {
                if(p-out+strlen(params[k])+1>154){err=1;break;}
                if(k>1)*p++=' ';
                strcpy(p,params[k]);p+=strlen(p);
            }
            s++;continue;
        }
        if(*s=='#'){*p++='0'+argc;s++;continue;}
        if(*s>='0'&&*s<='9'){
            v=params[*s++-'0'];
            if(p-out+strlen(v)>154){err=1;break;}
            while(*v)*p++=*v++;
            continue;
        }
        brace=*s=='{';
        if(brace) s++;
        if(brace&&bash.mode&&*s==35){s++;brace=2;}
        start=s;
        while(alpha(*s)||(*s>='0'&&*s<='9')) s++;
        /* Keep sparse literal indices in the existing variable cells.
         * Braces distinguish an index from a suffix on a scalar. */
        if(brace && bash.mode && bashVersion[0]=='2' && *s=='['){
            s++;
            if(*s<'0'||*s>'9'){err=2;break;}
            while(*s>='0'&&*s<='9')s++;
            if(*s++!=']'){err=2;break;}
        }
        if(s==start || s-start>46) {err=2;break;}
        v=variable(start,s-start);
        if(brace==2){
            if(*s!=125||p-out>151){err=1;break;}
            utoa(v?strlen(v):0,p,10);p+=strlen(p);s++;continue;
        }
        if(!v&&strict&&(!brace||*s=='}')){
            *s=0;shfail(start,BADPARAM);err=3;break;
        }
        if(brace) {
            if(*s=='}')s++;
            else if(bash.mode&&bashVersion[0]=='2'&&(*s=='#'||*s=='%'))
                v=trimPattern(v,&s);
            else v=parameter(start,s-start,v,&s);
        }
        if(v) {
            if(p-out+strlen(v)>154) {err=1;break;}
            while(*v) *p++=*v++;
        }
    }
    *p=0;
    if(!expanding&&wild&&glob(out,saved))strcpy(out,saved);
    return !err;
}
/* Les littéraux protégés gardent le bit QUOTE jusqu'à expand(). */
static u8 word(void) {
    char c,q=0;
    while(*src==' '||*src==9||*src==13) src++;
    if(*src=='#') while(*src && *src!=10) src++;
    if(!*src) return 0;
    c=*src++;
    if(c==')')return RP;
    if(c=='(')return LP;
    if(c==';'&&*src==';'){src++;return ENDARM;}
    if(c==10&&bash.mode)return 22;
    if(c==';'||c==10) return SEMI;
    if(c=='<') return IN;
    if(c=='>') { if(*src=='>') {src++;return APP;} return OUT; }
    if(c=='&') { if(*src=='&') {src++;return TAND;}return BG; }
    if(c=='|'||c=='^') { if(*src=='|') {src++;return TORF;} return TFIL; }
    src--;
    while(*src) {
        c=*src;
        if(q!=39&&(c=='`'||(c=='$'&&src[1]=='('))) {
            char close=c=='`'?'`':')';
            *dst++=*src++;
            if(close==')')*dst++=*src++;
            {
                char *end=closing(src,close);
                while(src<end)*dst++=*src++;
            }
            if(!*src){err=1;break;}
            *dst++=*src++;continue;
        }
        if(!q&&(c==')'||(bash.mode&&c=='(')))break;
        if(!q&&any(c," \t\r\n;|^&<>")) break;
        src++;
        if(q && c==q) {q=0;continue;}
        if(!q&&(c==39||c==34)) {q=c;continue;}
        if(c==92 && q!=39) {
            if(!*src) {err=1;break;}
            c=(*src++|128);
        } else if(q==39||(q==34&&(c=='*'||c=='?'||(bash.mode&&c=='{'&&(dst==pool||dst[-1]!='$'))))) c|=128;
        *dst++=c;
    }
    if(q) err=1;
    *dst++=0;
    return COMMAND;
}
/* Les tubes du shell sont sérialisés. Les programmes natifs conservent
 * leur tube coopératif. Les buffers sont dans le noyau, jamais sur disque. */
static char value[160],inname[80],outname[80];
#pragma code-name ("SHX")
#pragma rodata-name ("SHXR")
#pragma code-name ("SH")
#pragma rodata-name ("SHR")
static void listAlias(void){
    if(!bash.mode&&value[0]=='l'){
        if(!value[1])strcpy(value,"ls -la");
        else if(value[1]=='f' && !value[2])strcpy(value,"ls -FCa");
    }
}
#pragma code-name ("SHX")
#pragma rodata-name ("SHXR")
extern u16 stdinNode,fifoOut;
#pragma code-name ("SH")
#pragma code-name ("DIAG")
static u8 expandArgument(char *s, char *out, u8 context)
{
    u8 result;
    argumentContext = context;
    result = expand(s, out);
    argumentContext = 0;
    return result;
}

static u8 redirectInput(void){
    u16 ino;
    char *space=strchr(line,' ');
    if(space)*space=0;
    ino=findCommand(line);
    if(space)*space=' ';
    if(ino && (fs->mode(ino)&01001)==1){
        stdinNode=fs->find(inname);
        return !stdinNode || (fs->mode(stdinNode)&DIR)!=0;
    }
    if(strlen(line)+strlen(inname)>156)return 1;
    strcat(line," ");strcat(line,inname);
    return 0;
}
#pragma code-name ("SHX")
/* Prefix assignments and env must restore the caller even on errors. */
static u8 dispatch(u8 a,u8 b,u8 async) {
    char *eq;
    u8 op=0,used=0,n;
    u8 quotedArgs;
    inname[0]=outname[0]=line[0]=0;
    while(a<b) {
        if(typ[a]!=COMMAND) {
            n=typ[a++];
            if(a>=b||typ[a]!=COMMAND||!expand(shellWords[a++],value)||strlen(value)>79) return 1;
            if(n==IN) strcpy(inname,value);
            else {op=n;strcpy(outname,value);}
            continue;
        }
        if(!expandArgument(shellWords[a++],value,1)) return 1;
        if(!used&&!shFile)listAlias();
        eq=strchr(value,'=');
        if(!used&&eq && alpha(*value)) {
            setvar(value,eq-value,eq+1);continue;
        }
        if(used+strlen(value)+1>=157)return shfail(0,ARGLIST);
        /* Encode spaces inside sed and grep arguments and the printf format
         * before flattening argv into the command buffer. */
        if(!used)quotedArgs=strstr(value,"sed")||strstr(value,"grep");
        if(quotedArgs||!strcmp(line,"printf")||!strncmp(line,"export ",7)||!strcmp(line,"export")){
            char *space=value;
            while(*space){if(*space==' ')*space=31;space++;}
        }
        if(used) line[used++]=' ';
        strcpy(line+used,value);used+=strlen(value);
    }
    if(!strncmp(line,"exec ",5)){
        memmove(line,line+5,strlen(line+5)+1);flow=3;
    }
    if(trace&&!sink){text("+ ");text(line);emit(10);}
    if(!strcmp(line,"read")||!strncmp(line,"read ",5))return readvars(inname);
    if(!used&&!op) return err;
    if(inname[0]&&redirectInput())return 1;
    if(op){
        u16 node=fs->find(outname);
        if(node && (fs->mode(node)&0170000)==0010000){
            fifoOut=node;op=0;
        }
    }
    if(async) {
        char *name=!strncmp(line,"run ",4)?line+4:line;
        if(strlen(name)>148||op)return 1;
        strcpy(saved,name);strcpy(line,"start ");strcat(line,saved);
    }

    if(!strcmp(line,"false")) return 1;

    if(op) {
        output=storefile(outname,value,0,op==APP);
        if(!output)return shfail(outname,BADCREATE);
        writepos=fs->size(output);
    }
    failed=0;
    if(!used||!strcmp(line,"true")||!strcmp(line,":")){output=0;return 0;}
    n=builtin();
    if(n==255)runExternal();else failed=n;
    output=0;
    return failed;
}
#pragma code-name ("SH")
static u8 simple(u8 a,u8 b,u8 async){
    u8 n=a,rc=1,i,clean=0;
    u8 env=!strcmp(shellWords[a],"env")||!strcmp(shellWords[a],"/bin/env");
    if(env){
        n++;
        if(n<b && !strcmp(shellWords[n],"-i")){clean=1;n++;}
    }
    i=n;
    while(n<b&&typ[n]==COMMAND&&alpha(shellWords[n][0])&&strchr(shellWords[n],'='))n++;
    if((!env&&(n==a||n==b||typ[n]!=COMMAND)) || (env&&n==a+1))
        return dispatch(a,b,async);
    if(grouped)return 1;
    environment(2);
    if(clean){
        u8 j;
        for(j=0;j<NVARS;j++)if(attributes[j]==1)attributes[j]=0;
    }
    while(i<n){
        if(!expand(shellWords[i++],value)||exportVar(value))goto done;
    }
    if(n<b)rc=dispatch(n,b,async);
    else {strcpy(line,"env");failed=0;runExternal();rc=failed;}
done:
    environment(1);
    return rc;
}

#pragma code-name ("SH")
#pragma rodata-name ("SHR")
extern u8 *sink,*pipein;
extern u16 pipeLen,sinkLen;
/* Deux niveaux de listes de fichiers, indépendants du tampon value. */
static char lists[2][156];
static u8 loops,inFunction;
static u8 fillArguments(Tree *t){
#define savedArgs ((char (*)[48])0x7100)
    u8 i;
    for(i=t->left+1;i<t->right;i++){
        if(typ[i]!=COMMAND||!expand(shellWords[i],value)||strlen(value)>47)return 0;
        strcpy(savedArgs[i-t->left],value);
    }
    return 1;
#undef savedArgs
}
#pragma code-name ("CODE")
/* Une seule activation pour borner la pile C sur la machine de base. */
static u8 callFunction(Tree *t){
#define savedArgs ((char (*)[48])0x7100)
    u8 old=argc,i,rc=1;
    if(inFunction||t->right-t->left>10)return 2;
    memcpy(savedArgs,params,sizeof(params));auxblock(2,0,0x26,savedArgs);
    if(!fillArguments(t))goto done;
    memcpy(params,savedArgs,sizeof(params));
    argc=t->right-t->left-1;
    for(i=argc+1;i<10;i++)params[i][0]=0;
    inFunction=1;
    rc=eval(t->other);
    inFunction=0;
    if(flow==3)flow=0;
done:
    auxblock(1,0,0x26,savedArgs);memcpy(params,savedArgs,sizeof(params));argc=old;
    return rc;
#undef savedArgs
}
#pragma code-name ("SH")
/* La sélection des tubes suit le même ordre de recherche que exec. */
static u8 streamTask(char *name){
    u16 ino=findCommand(name);
    return ino&&(fs->mode(ino)&01001)==1;
}
/* Le séparateur interne 30 distingue les arguments du producteur
 * de ceux du lecteur sans changer la syntaxe historique de pipe. */
static u8 pipeArgs(Tree *t){
    u8 i=t->left;
    if(!streamTask(shellWords[i]))return 0;
    while(i<t->right){
        if(typ[i]!=COMMAND||strchr(shellWords[i],'`')||strstr(shellWords[i],"$(")||
           !expandArgument(shellWords[i],value,2)||strlen(line)+strlen(value)>155||strchr(value,30))return 0;
        /* Les montages externes et printf ont un traitement spécifique
         * dans simple(). Conserver ce chemin pour les formats cités. */
        if(!strncmp(value,"/net",4)||!strncmp(value,"/pro",4)||
           !strcmp(value,"printf"))return 0;
        if(i!=t->left)strcat(line," ");
        strcat(line,value);
        i++;
    }
    return 1;
}
#include "out/executor.inc"
static u8 eval(u8 node) {
    Tree *t=tree+node;
    u8 i,rc=0;
    u8 *dest;
    if(flow)return status;
    if(!node)return 0;
    if(budget<8192 && REG(0xc000)==0x83) {
        REG(0xc010)=0;flow=3;interrupted=1;return status=130;
    }
    if(!budget||err||++depth>20) {err=1;return 1;}
    budget--;
    if(bash.mode && bashVersion[0]=='2'){
        switch(t->type){
        case 23: /* [[ value == pattern ]] or [[ value != pattern ]] */
            if(expand(shellWords[t->left],value))
                rc=matches(shellWords[t->right],value)==t->other;
            else rc=2;
            goto done;
        case TIF: rc=execute_if_command(t);goto done;
        case TWH: case TUN: rc=execute_while_or_until(t,t->type);goto done;
        case TAND: case TORF: rc=execute_connection(t);goto done;
        }
    }
    switch(t->type) {
    case COMMAND:
        rc=simple(t->left,t->right,t->other);
        fifoOut=stdinNode=0;
        if(rc==130){flow=3;interrupted=1;}
        break;
    case LP:
        if(grouped){err=1;return 1;}
        grouped=1;
        environment(2);
        strcpy(oldpath,pathbuf);
        rc=eval(t->left);
        chdir65(oldpath);environment(1);grouped=0;
        break;
    case ALT:
        if(!expand(shellWords[t->left],value))break;
        for(i=t->right;i;i=tree[i].other) {
            u8 k=tree[i].left;
            while(!matches(shellWords[k],value)&&typ[k+1]==TFIL)k+=2;
            if(matches(shellWords[k],value)){rc=eval(tree[i].right);break;}
        }
        break;
    case TLST: eval(t->left); rc=eval(t->right);break;
    case TAND: rc=eval(t->left);if(!rc)rc=eval(t->right);break;
    case TORF: rc=eval(t->left);if(rc)rc=eval(t->right);break;
    case TFIL:
        if(!sink&&!output&&tree[t->right].type==COMMAND&&
           tree[t->right].right==tree[t->right].left+1&&pageTarget(shellWords[tree[t->right].left])){
            paging=REG(0xe064)-1;
            rc=eval(t->left);
            paging=0;
            break;
        }
        /* Deux programmes natifs communiquent directement par fd 1 et 0. */
        if(!shellBusy&&tree[t->left].type==COMMAND&&tree[t->right].type==COMMAND) {
            Tree *a=&tree[t->left],*b=&tree[t->right];
            strcpy(line,"pipe ");
            if(pipeArgs(a)){
                strcat(line,"\036");
                if(pipeArgs(b)){
                    failed=0;runExternal();rc=failed;break;
                }
            }
        }
        dest=sink;
        sink=dest==(u8*)0xa00?(u8*)0xd00:(u8*)0xa00;
        sinkLen=0;
        rc=eval(t->left);
        if(sinkLen>=768&&(failed||(sinkLen>768&&!pipeBlock(2,sink,sinkLen-1))))
            rc=shfail(0,PIPERR);
        pipein=sink;pipeLen=sinkLen;
        sink=dest;sinkLen=0;
        if(!rc) rc=eval(t->right);
        pipein=0;pipeLen=0;
        break;
    case 20: rc=callFunction(t);break;
    case 19: rc=!eval(t->left);break;
    case TIF: rc=eval(t->left)?eval(t->other):eval(t->right);break;
    case TFOR:
        if(loops>=2){err=1;break;}
        loops++;
        for(i=1;!err;i++) {
            char *part=lists[loops-1],*next;
            u8 many=0;
            if(t->other==t->left+1) {
                if(i>argc)break;
                strcpy(value,params[i]);
            } else {
                if(t->left+1+i>=t->other)break;
                if(!expand(shellWords[t->left+1+i],value))break;
            }
            if(t->other!=t->left+1) {
                char *raw=shellWords[t->left+1+i];
                many=strchr(raw,'*')!=0||strchr(raw,'?')!=0;
            }
            strcpy(part,value);
            do {
                next=many?split(part):0;
                setvar(shellWords[t->left],strlen(shellWords[t->left]),part);
                rc=eval(t->right);
                if(flow==2)flow=0;
                part=next;
            }while(!flow&&!err&&part&&*part);
            if(flow)break;
        }
        loops--;if(flow==1)flow=0;
        break;
    case TWH: case TUN:
        while(!flow&&!err&&(!eval(t->left))==(t->type==TWH)) {
            rc=eval(t->right);
            if(flow==2)flow=0;
        }
        if(flow==1)flow=0;
        break;
    }
done:
    depth--;
    status=rc;
    return rc;
}
#pragma code-name ("SHX")
#pragma rodata-name ("SHXR")
/* Document littéral en fin de commande. Chercher une ligne complète
 * avant de consommer le délimiteur. Relire le tampon si nécessaire. */
static u8 document(u16 *n,u16 used,u8 eof) {
    u16 first=*n+1,i=first,start;
    char *tag=shellWords[at-1],*p;
    for(p=tag;*p;p++)*p&=127;
    while(i<used) {
        start=i;
        while(i<used&&script[i]!=10)i++;
        if(i==used&&!eof)return 0;
        if(i-start==strlen(tag)&&!strncmp(script+start,tag,i-start)) {
            if(start-first>768||!*tag)break;
            pipein=(u8*)0xa00;
            pipeLen=start-first;
            memcpy(pipein,script+first,pipeLen);
            *n=i;at-=3;
            return 1;
        }
        i++;
    }
    return 0;
}
/* V7 cmd.c, synbad et prsym. Les opérateurs n'ont pas de chaîne
 * associée dans le tableau shellWords, contrairement aux mots ordinaires. */
static void syntaxError(void){
    static const char *tokens[]={
        "end of file","","&&","||","","|","","","","",";","<",">",">>","&","",";;",")","("
    };
    if(shFile){text(shFile);text(": ");}
    text("syntax error: `");
    if(TOK==COMMAND)text(ARG);else text(tokens[TOK<=LP?TOK:0]);
    text("' unexpected\n");
}
#pragma code-name ("SH")
#pragma rodata-name ("SHR")
/* Avoid loading the V7 grammar for ordinary word-only commands.
 * Reserved shellWords must still reach the full parser in multiline scripts. */
static u8 simpleWords(void){
    static const char reserved[]="if\0then\0else\0elif\0fi\0case\0esac\0for\0while\0until\0do\0done\0{\0}\0";
    const char *r=reserved;
    u8 i;
    if(!bash.count)return 0;
    for(i=0;i<bash.count;i++)if(typ[i]!=COMMAND)return 0;
    while(*r){
        if(!strcmp(shellWords[0],r))return 0;
        r+=strlen(r)+1;
    }
    tree[1].type=COMMAND;
    tree[1].left=tree[1].other=0;
    tree[1].right=at=bash.count;
    return 1;
}
void shellBody(char *s) {
    u8 root;
    u16 ino=0,n=0,used=0,morepos=0;
    u32 offset=0,size=0;
    char *arg,*name;
    u8 more=0;
    shFile=0;argc=flow=interrupted=0;
    if(bash.mode)setvar("BASH_VERSION",12,bashVersion);
    memset(params,0,sizeof(params));
    /* Le script remplace ensuite le nom interactif dans $0. */
    strcpy(params[0],bash.mode?(bashVersion[0]==50?"/bin/bash-2.05b":bashPath):"/bin/sh");
    if(!variable("SHELL",5))setvar("SHELL",5,"/bin/sh");
    if(!strncmp(s,"eval ",5)) {
        err=0;
        if(!expand(s+5,value)){status=shfail(0,BADSUB);return;}
        strcpy(line,value);s=line;
    }
    if(!strncmp(s,"sh -c ",6)) {
        s=skipspace(s+6);
        if((*s==39||*s==34)&&strlen(s)>1&&s[strlen(s)-1]==*s) {
            s[strlen(s)-1]=0;s++;
        }
    } else if(!strncmp(s,"sh ",3)||!strncmp(s,". ",2)) {
        name=skipspace(strchr(s,' ')+1);
        for(;;) {
            arg=split(name);
            if(strlen(name)>=48){status=shfail(0,ARGLIST);return;}
            strcpy(params[argc],name);
            if(!*arg)break;
            if(++argc>=10){status=shfail(0,ARGLIST);return;}
            name=arg;
        }
        ino=fs->find(params[0]);
        if(!ino||(fs->mode(ino)&DIR)){status=shfail(params[0],BADOPEN);return;}
        enableScript();
        shFile=params[0];size=fs->size(ino);
    }
    /* Le texte d'une commande composée doit tenir dans script.
     * Une lecture anticipée évite de relire chaque ligne sur le disque. */
nextline:
    if(ino) {
        if(offset==size&&!used)return;
        if(!used||more) {
            if(used==sizeof(script)-1){status=shfail(0,NOSPACE);return;}
            n=fs->read(ino,offset,script+used,sizeof(script)-1-used);
            if(!n){status=shfail(0,ILLEGAL);return;}
            offset+=n;used+=n;
        }
continued:
        script[used]=0;s=script;
        n=more?morepos:0;
        while(n<used&&script[n]!=10)n++;
        if(n==used&&offset<size){morepos=n;more=1;goto nextline;}
        script[n]=0;
    }
    src=s;dst=pool;nodes=err=depth=at=0;budget=8192;
    do {
        shellWords[at]=dst;
        TOK=word();
        if(!TOK) break;
        at++;
    } while(at<NWORDS-1 && !err);
    if(at>=NWORDS-1) err=1;
    if(ino&&at>=4&&typ[at-3]==IN&&typ[at-2]==IN&&typ[at-1]==COMMAND) {
        if(!document(&n,used,offset==size)){
            if(offset==size){status=shfail(0,SYNMSG);return;}
            script[n]=10;more=1;morepos=n;goto nextline;
        }
    }
    bash.count=at;TOK=0;at=0;
    if(!err&&!bash.mode&&simpleWords())root=1;
    else if(!err){
        bash.words=shellWords;bash.types=typ;bash.tree=tree;
        bash.end=dst;bash.limit=pool+sizeof(pool);
        root=bashParse();
        err=bash.error;
        at=bash.count;
    }else root=0;
    if(ino&&err&&!TOK&&n<used&&(n+1<used||offset<size)) {
        script[n]=10;morepos=n+1;more=1;
        if(n+1<used)goto continued;
        goto nextline;
    }
    if(err||TOK) {pipein=0;status=2;if(bash.mode)text("bash: syntax error\n");else syntaxError();return;}
    failed=eval(root);pipein=0;pipeLen=0;
    if(interrupted){
        text("^C\n");
        if(*onint){strcpy(line,onint);runExternal();}
        status=130;
    }
    if(err&&err!=3)shfail(0,err==2?BADSUB:NOSPACE);
    if(bash.mode==1&&flow==3)bash.mode=0;
    if(ino&&!flow&&!err) {
        if(n<used)n++;
        used-=n;memmove(script,script+n,used);more=0;
        if(REG(0xc000)==0x83){REG(0xc010)=0;status=130;return;}
        goto nextline;
    }
}

#pragma code-name ("DIAG")
/* Les deux premiers blocs gardent les 1024 premiers octets de vars.
 * Le troisième contient la fin de vars, le chemin, les options et le trap.
 * $7100 n'est utilisé qu'à l'entrée et à la sortie, jamais pendant cc. */
void bashContext(u8 op){
    u8 *buf=(u8*)0x7100;
    if(op==2){
        reserveShell(1);
        memcpy(buf,(char*)vars+1024,128);
        strcpy((char*)buf+128,pathbuf);
        strcpy((char*)buf+208,onint);
        memcpy(buf+290,attributes,NVARS);buf[288]=strict;buf[289]=trace;
    }
    auxblock(op,0,0x20,vars);
    auxblock(op,0,0x22,(char*)vars+512);
    auxblock(op,0,0x24,buf);
    if(op==2){
        u8 i;
        for(i=3;i<23;i++)if(!attributes[i]){
            vars[i][0]=0;
            while(i<22&&attributes[i+1]==2){attributes[++i]=0;vars[i][0]=0;}
        }
    }
    if(op==1){
        reserveShell(0);
        memcpy((char*)vars+1024,buf,128);
        chdir65((char*)buf+128);
        strcpy(onint,(char*)buf+208);
        memcpy(attributes,buf+290,NVARS);strict=buf[288];trace=buf[289];
    }
}
