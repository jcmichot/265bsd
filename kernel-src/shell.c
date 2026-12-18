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
#define ARG words[at]
#include "bash/frame.h"
#pragma bss-name ("SHELLSTATE")
static Tree tree[NNODES];
static char script[1024],pool[1152],*words[NWORDS];
#pragma bss-name ("BSS")
char vars[NVARS][48];
#pragma bss-name ("SHELLSTATE")
static u8 typ[NWORDS],at,nodes,err,depth,status;
static u16 budget;
static char *src,*dst;
static u8 cmd(void);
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
static char *variable(const char *s,u8 len,u8 assign) {
    u8 i;
    char *freevar=0;
    for(i=0;i<NVARS;i++) {
        if(!vars[i][0]) {
            if(!freevar)freevar=vars[i];
            continue;
        }
        if(!strncmp(vars[i],s,len)&&vars[i][len]=='=') return vars[i]+len+1;
    }
    if(!assign||!freevar)return 0;
    memcpy(freevar,s,len);freevar[len]='=';
    return freevar+len+1;
}
static void setvar(char *s,u8 len,char *v) {
    char *p;
    if(!len||len+strlen(v)>46 || !(p=variable(s,len,1))) {err=1;return;}
    strcpy(p,v);
}
/* Sauvegarde des variables du groupe entre parenthèses. Trois blocs
 * auxiliaires sous $1000, distincts des zones de make et de Bash. */
#pragma code-name("DIAG")
static void environment(u8 op){
    char *tail=(char*)vars+1024;
    char *buf=(char*)0x7100;
    auxblock(op,0,10,vars);
    auxblock(op,0,12,(char*)vars+512);
    if(op==2)memcpy(buf,tail,128);
    auxblock(op,0,14,buf);
    if(op==1)memcpy(tail,buf,128);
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
                strcpy(capture,"let ");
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
        if(s==start || s-start>46) {err=2;break;}
        v=variable(start,s-start,0);
        if(brace==2){
            if(*s!=125||p-out>151){err=1;break;}
            utoa(v?strlen(v):0,p,10);p+=strlen(p);s++;continue;
        }
        if(!v&&strict&&(!brace||*s=='}')){
            *s=0;shfail(start,BADPARAM);err=3;break;
        }
        if(brace) {
            if(*s=='}')s++;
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
static u8 is(const char *s) { return TOK==COMMAND && !strcmp(ARG,s); }
static u8 stop(void) {
    return is("}")||TOK==RP||TOK==ENDARM||is("esac")||is("elif")||is("then")||is("else")||is("fi")||is("do")||is("done");
}
static void expect(const char *s) {
    if(is(s)) at++;
    else err=1;
}
static u8 makelist(u8 type,u8 l,u8 r) {
    Tree *t;
    if(nodes>=NNODES-1) {err=1;return 0;}
    t=&tree[++nodes];
    t->type=type;t->left=l;t->right=r;t->other=0;
    return nodes;
}
static u8 item(void) {
    u8 i=at,t,b;
    if(err||!TOK||(stop()&&!is("elif"))) return 0;
    if(is("{")) {
        at++;t=cmd();expect("}");return t;
    }
    if(TOK==LP) {
        at++;t=makelist(LP,0,0);
        tree[t].left=cmd();
        if(TOK==RP)at++;else err=1;
        return t;
    }
    if(is("case")) {
        u8 arm,last=0;
        at++;
        if(TOK!=COMMAND){err=1;return 0;}
        t=makelist(ALT,at,0);at++;expect("in");
        while(!err) {
            while(TOK==SEMI)at++;
            if(is("esac")){at++;break;}
            if(TOK!=COMMAND){err=1;return 0;}
            arm=makelist(ALT,at,0);at++;
            while(TOK==TFIL){
                at++;if(TOK!=COMMAND){err=1;return 0;}
                at++;
            }
            if(TOK!=RP){err=1;return 0;}
            at++;
            if(last)tree[last].other=arm;else tree[t].right=arm;
            last=arm;tree[arm].right=cmd();
            if(TOK==ENDARM)at++;else if(!is("esac"))err=1;
        }
        return t;
    }
    if(is("if")||is("elif")) {
        at++;t=makelist(TIF,0,0);
        tree[t].left=cmd();expect("then");
        tree[t].right=cmd();
        if(is("elif")) {if(++depth>6){err=1;return 0;}tree[t].other=item();depth--;return t;}
        if(is("else")) {at++;tree[t].other=cmd();}
        expect("fi");
        return t;
    }
    if(is("for")) {
        at++;t=makelist(TFOR,at,0);
        if(TOK!=COMMAND) {err=1;return 0;}
        at++;
        if(is("in")){at++;while(TOK==COMMAND)at++;}
        else if(TOK!=SEMI)err=1;
        tree[t].other=at;
        while(TOK==SEMI) at++;
        expect("do");tree[t].right=cmd();expect("done");return t;
    }
    if(is("while")||is("until")) {
        b=is("until")?TUN:TWH;at++;
        t=makelist(b,0,0);
        tree[t].left=cmd();expect("do");
        tree[t].right=cmd();expect("done");return t;
    }
    while(TOK==COMMAND||(TOK>=IN&&TOK<=APP)) at++;
    if(at==i) {err=1;return 0;}
    return makelist(COMMAND,i,at);
}
static u8 term(void) {
    u8 t=item(),r;
    while(!err && TOK==TFIL) {
        at++;r=item();
        if(!r) err=1;
        t=makelist(TFIL,t,r);
    }
    return t;
}
static u8 list(void) {
    u8 r=term(),b,t;
    while(!err && r && (TOK==TAND||TOK==TORF)) {
        b=TOK;at++;t=term();
        if(!t) err=1;
        r=makelist(b,r,t);
    }
    return r;
}
static u8 cmd(void) {
    u8 t=0,next;
    if(++depth>6) {err=1;return 0;}
    while(TOK==SEMI) at++;
    while(!err && TOK && !stop()) {
        next=list();
        if(TOK==BG) {
            if(tree[next].type!=COMMAND){err=1;return 0;}
            tree[next].other=1;TOK=SEMI;
        }
        t=t?makelist(TLST,t,next):next;
        if(TOK!=SEMI) break;
        while(TOK==SEMI) at++;
    }
    depth--;
    return t;
}
/* Les tubes du shell sont sérialisés. Les programmes natifs conservent
 * leur tube coopératif. Les buffers sont dans le noyau, jamais sur disque. */
static char value[160],inname[80],outname[80];
#pragma code-name ("SHX")
#pragma rodata-name ("SHXR")
static u8 simple(u8 a,u8 b,u8 async) {
    char *eq;
    u8 op=0,used=0,n;
    inname[0]=outname[0]=line[0]=0;
    while(a<b) {
        if(typ[a]!=COMMAND) {
            n=typ[a++];
            if(a>=b||typ[a]!=COMMAND||!expand(words[a++],value)||strlen(value)>79) return 1;
            if(n==IN) strcpy(inname,value);
            else {op=n;strcpy(outname,value);}
            continue;
        }
        if(!expand(words[a++],value)) return 1;
        eq=strchr(value,'=');
        if(!used&&eq && alpha(*value)) {
            setvar(value,eq-value,eq+1);continue;
        }
        if(used+strlen(value)+1>=157)return shfail(0,ARGLIST);
        /* Préserver les espaces du format printf malgré les arguments
         * aplatis du moniteur de commandes. */
        if(used==6&&!strcmp(line,"printf")){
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
    if(!used&&!op) return 0;
    if(async) {
        char *name=!strncmp(line,"run ",4)?line+4:line;
        if(strlen(name)>148||op||inname[0])return 1;
        strcpy(saved,name);strcpy(line,"start ");strcat(line,saved);
    }

    if(!strcmp(line,"false")) return 1;
    if(inname[0]) {
        if(strlen(line)+strlen(inname)>156) return 1;
        strcat(line," ");strcat(line,inname);
    }
    if(op) {
        output=storefile(outname,value,0,op==APP);
        if(!output)return shfail(outname,BADCREATE);
        writepos=fs->size(output);
    }
    failed=0;
    if(!used||!strcmp(line,"true")||!strcmp(line,":")){output=0;return 0;}
    n=builtin();
    if(n==255)execute();else failed=n;
    output=0;
    return failed;
}
#pragma code-name ("SH")
#pragma rodata-name ("SHR")
extern u8 *sink,*pipein;
extern u16 pipeLen,sinkLen;
/* Deux niveaux de listes de fichiers, indépendants du tampon value. */
static char lists[2][156];
static u8 loops,inFunction;
#pragma code-name ("CODE")
/* Une seule activation pour borner la pile C sur la machine de base. */
static u8 callFunction(Tree *t){
    char (*savedArgs)[48]=(void*)0x7100;
    u8 old=argc,i,rc=1;
    if(inFunction||t->right-t->left>10)return 2;
    memcpy(savedArgs,params,sizeof(params));auxblock(2,0,0x26,savedArgs);
    for(i=t->left+1;i<t->right;i++){
        if(typ[i]!=COMMAND||!expand(words[i],value)||strlen(value)>47)goto done;
        strcpy(savedArgs[i-t->left],value);
    }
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
}
#pragma code-name ("SH")
/* La sélection des tubes suit le même ordre de recherche que exec. */
static u8 streamTask(char *name){
    char path[25];
    u16 ino=0;
    if(strlen(name)<=14&&!strchr(name,'/')){
        strcpy(path,"/usr/bin/");strcat(path,name);
        ino=fs->find(path+4);
        if(!ino)ino=fs->find(path);
    }
    if(!ino)ino=fs->find(name);
    return ino&&(fs->mode(ino)&01001)==1;
}
/* Le séparateur interne 30 distingue les arguments du producteur
 * de ceux du lecteur sans changer la syntaxe historique de pipe. */
static u8 pipeArgs(Tree *t){
    u8 i=t->left;
    if(!streamTask(words[i]))return 0;
    while(i<t->right){
        if(typ[i]!=COMMAND||strchr(words[i],'`')||strstr(words[i],"$(")||
           !expand(words[i],value)||strlen(line)+strlen(value)>155||strchr(value,30))return 0;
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
    switch(t->type) {
    case COMMAND:
        rc=simple(t->left,t->right,t->other);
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
        if(!expand(words[t->left],value))break;
        for(i=t->right;i;i=tree[i].other) {
            u8 k=tree[i].left;
            while(!matches(words[k],value)&&typ[k+1]==TFIL)k+=2;
            if(matches(words[k],value)){rc=eval(tree[i].right);break;}
        }
        break;
    case TLST: eval(t->left); rc=eval(t->right);break;
    case TAND: rc=eval(t->left);if(!rc)rc=eval(t->right);break;
    case TORF: rc=eval(t->left);if(rc)rc=eval(t->right);break;
    case TFIL:
        if(!sink&&!output&&tree[t->right].type==COMMAND&&
           tree[t->right].right==tree[t->right].left+1&&pageTarget(words[tree[t->right].left])){
            paging=23;
            rc=eval(t->left);
            paging=0;
            break;
        }
        /* Deux programmes natifs communiquent directement par fd 1 et 0. */
        if(!groupPresent()&&tree[t->left].type==COMMAND&&tree[t->right].type==COMMAND) {
            Tree *a=&tree[t->left],*b=&tree[t->right];
            strcpy(line,"pipe ");
            if(pipeArgs(a)){
                strcat(line,"\036");
                if(pipeArgs(b)){
                    failed=0;execute();rc=failed;break;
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
                if(!expand(words[t->left+1+i],value))break;
            }
            if(t->other!=t->left+1) {
                char *raw=words[t->left+1+i];
                many=strchr(raw,'*')!=0||strchr(raw,'?')!=0;
            }
            strcpy(part,value);
            do {
                next=many?split(part):0;
                setvar(words[t->left],strlen(words[t->left]),part);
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
    char *tag=words[at-1],*p;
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
 * associée dans le tableau words, contrairement aux mots ordinaires. */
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
void sh(char *s) {
    u8 root;
    u16 ino=0,n=0,used=0,morepos=0;
    u32 offset=0,size=0;
    char *arg,*name;
    u8 more=0;
    shFile=0;argc=flow=interrupted=0;
    if(bash.mode)setvar("BASH_VERSION",12,"1.14.7-bsd65");
    memset(params,0,sizeof(params));
    /* Le script remplace ensuite le nom interactif dans $0. */
    strcpy(params[0],bash.mode?"/bin/bash":"/bin/sh");
    if(!variable("SHELL",5,0))setvar("SHELL",5,"/bin/sh");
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
        words[at]=dst;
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
    if(bash.mode&&!err){
        bash.words=words;bash.types=typ;bash.tree=tree;
        bash.end=dst;bash.limit=pool+sizeof(pool);
        root=bashParse();
        err=bash.error;
        at=bash.count;
    }else root=cmd();
    if(ino&&err&&!TOK&&n<used&&(n+1<used||offset<size)) {
        script[n]=10;morepos=n+1;more=1;
        if(n+1<used)goto continued;
        goto nextline;
    }
    if(err||TOK) {pipein=0;status=2;if(bash.mode)text("bash: syntax error\n");else syntaxError();return;}
    failed=eval(root);pipein=0;pipeLen=0;
    if(interrupted){
        text("^C\n");
        if(*onint){strcpy(line,onint);execute();}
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
        memset(bash.aliases,0,sizeof(bash.aliases));
        memcpy(buf,(char*)vars+1024,128);
        strcpy((char*)buf+128,pathbuf);
        strcpy((char*)buf+208,onint);
        buf[288]=strict;buf[289]=trace;
    }
    auxblock(op,0,0x20,vars);
    auxblock(op,0,0x22,(char*)vars+512);
    auxblock(op,0,0x24,buf);
    if(op==1){
        reserveShell(0);
        memcpy((char*)vars+1024,buf,128);
        chdir65((char*)buf+128);
        strcpy(onint,(char*)buf+208);
        strict=buf[288];trace=buf[289];
    }
}
