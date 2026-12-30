/* Extensions du shell. Le segment SHX est rechargé avec SH au retour
 * de toute commande qui a utilisé un autre module. */
#pragma code-name ("SHX")
#pragma rodata-name ("SHXR")
#pragma bss-name ("TASKDATA")
extern u8 *sink,*pipein;
extern u16 pipeLen,sinkLen;
char capture[160];
#pragma bss-name ("SHELLSTATE")
static char saved[160],params[10][48],onint[80];

static char oldpath[80];
#pragma bss-name ("TASKDATA")
static u8 trace,strict,argc,flow,interrupted,grouped;
static char *skipspace(char *p) {
    while(*p==' '||*p==9)p++;
    return p;
}
static char *split(char *p) {
    char *end=strchr(p,' ');
    if(!end)return p+strlen(p);
    *end++=0;
    return skipspace(end);
}
static u8 matches(char *pat,char *word) {
    char *star=0,*retry=0;
    while(*word) {
        if(*pat=='*'){star=++pat;retry=word;continue;}
        if(*pat=='?'||*pat==*word){pat++;word++;continue;}
        if(!star)return 0;
        pat=star;word=++retry;
    }
    while(*pat=='*')pat++;
    return !*pat;
}
/* Reference implementation of the shell-fast.s capability check.
 * The file starts with a 16-byte a.out header and a three-byte jump.
 * A program with the common startup can build its own argument vector. */
static u8 argumentContext;
static u8 acceptsPatterns(void)
{
    char *command = line, *end, tag[3], savedByte;
    u16 node;
    if (!argumentContext) return 0;
    if (argumentContext == 2) {
        command = strchr(line, 30);
        command = command ? command + 1 : line + 5;
    }
    while (*command) {
        end = command;
        while (*end && *end != ' ') ++end;
        savedByte = *end;
        *end = 0;
        node = findCommand(command);
        *end = savedByte;
        if (!node || fs->read(node, 19, tag, 3) != 3) return 0;
        if (!memcmp(tag, "AV1", 3)) return 1;
        if (memcmp(tag, "AVW", 3) || !savedByte) return 0;
        command = end + 1;
        if (*command == '-') {
            if (!strncmp(command, "-n ", 3)) command += 3;
            while (*command && *command != ' ') ++command;
            if (*command) ++command;
        }
    }
    return 0;
}
/* Expansion de la dernière composante dans un répertoire V7. */
static u8 glob(char *arg,char *result) {
    char entry[17],*pat=strrchr(arg,'/');
    u16 off=0,dir=cwd;
    u8 prefix=0,used=0,n;
    if (acceptsPatterns()) {
        *arg |= 128;
        return 0;
    }
    if(pat) {
        *pat=0;
        dir=fs->find(*arg?arg:"/");
        *pat++='/';prefix=pat-arg;
    } else pat=arg;
    if(!(fs->mode(dir)&DIR))return 0;
    entry[16]=0;
    while(off<65520u&&fs->read(dir,off,entry,16)==16) {
        off+=16;
        if(!*(u16*)entry||(*pat!='.'&&entry[2]=='.')||!matches(pat,entry+2))continue;
        n=strlen(entry+2);
        if(used+prefix+n+1>154){err=1;return 0;}
        if(used)result[used++]=' ';
        memcpy(result+used,arg,prefix);used+=prefix;
        strcpy(result+used,entry+2);used+=n;
    }
    return used;
}
/* Une substitution simple garde la ligne de commande et le tube parent. */
static char *subcommand(char *p,u8 n) {
    u8 *old=sink;
    u16 oldlen=sinkLen,i;
    if(n>=156){err=1;return 0;}
    strcpy(saved,line);
    memcpy(line,p,n);line[n]=0;
    sink=(u8*)capture;sinkLen=0;failed=0;
    runExternal();
    while(sinkLen&&capture[sinkLen-1]==10)sinkLen--;
    if(sinkLen>154){err=1;sinkLen=0;}
    for(i=0;i<sinkLen;i++)if(capture[i]==10)capture[i]=' ';
    capture[sinkLen]=0;
    sink=old;sinkLen=oldlen;strcpy(line,saved);
    return capture;
}
/* Paramètres positionnels et opérateurs de substitution V7.
 * Le mot de remplacement est littéral, sans expansion récursive. */
static char *parameter(char *name,u8 len,char *v,char **cursor) {
    char *s=*cursor,*word,op;
    u8 present=v!=0,n;
    if(*s==':'){present=present&&*v;s++;}
    op=*s++;
    word=s;
    while(*s&&*s!='}')s++;
    if(!*s||s-word>154||!any(op,"-+=?")){err=2;return 0;}
    *cursor=s+1;
    if(op=='+'?!present:present)return op=='+'?0:v;
    n=s-word;
    memcpy(saved,word,n);saved[n]=0;
    if(op=='=')setvar(name,len,saved);
    if(op=='?'){text(saved);emit(10);flow=3;err=1;return 0;}
    return saved;
}
static u8 readvars(char *file) {
    u8 i=0,c;
    char *p,*next,*val=saved;
    if(*file||pipein) {
        u16 ino=0,n;
        if(*file) {
            ino=fs->find(file);
            if(!ino||!(fs->mode(ino)&REGULAR))return shfail(file,BADOPEN);
            n=fs->read(ino,0,saved,155);
        } else {
            n=pipeLen>155?155:pipeLen;
            memcpy(saved,pipein,n);
        }
        if(!n)return 1;
        while(i<n&&saved[i]!=10&&saved[i]!=13)i++;
        if(i==155)return 1;
    } else {
        for(;;) {
            flush();c=key();
            if(c==3||c==4)return 1;
            if(c==13)break;
            if(c==8||c==127){if(i){i--;emit(8);}}
            else if(i<154){saved[i++]=c;emit(c);}
        }
        emit(10);
    }
    saved[i]=0;
    if(!line[4])setvar("REPLY",5,saved);
    else {
        p=skipspace(line+5);
        while(*p) {
            next=split(p);val=skipspace(val);
            if(*next){
                char *rest=split(val);
                setvar(p,strlen(p),val);val=rest;
            } else setvar(p,strlen(p),val);
            p=next;
        }
    }
    return err;
}
static u8 lastBuiltin(void);
#pragma code-name ("SH")
static u8 exportVar(char *name){
    char *eq=strchr(name,'=');
    u8 len=eq?eq-name:strlen(name),i;
    if(!len||!alpha(*name))return 1;
    for(i=0;name[i];i++)if(name[i]==31)name[i]=' ';
    if(eq || slotOf(name,len)==NVARS)setvar(name,len,eq?eq+1:"");
    i=slotOf(name,len);
    if(i==NVARS||err)return 1;
    attributes[i]=1;
    return 0;
}
#pragma code-name ("SHX")
static u8 builtin(void) {
    char *p;
    u8 i;
    if(!strncmp(line,"export ",7)){
        char *next;
        p=line+7;
        while(*p){
            next=split(p);
            if(exportVar(p))return 1;
            p=next;
        }
        return 0;
    }
    if(!strncmp(line,"[ ",2)) {
        i=strlen(line);
        if(i>154||i<4||strcmp(line+i-2," ]"))return 1;
        line[i-2]=0;strcpy(saved,line+2);strcpy(line,"test ");strcat(line,saved);return 255;
    }
    if(!strcmp(line,"break")){flow=1;return 0;}
    if(!strcmp(line,"continue")){flow=2;return 0;}
    if(!strncmp(line,"exit",4)&&(!line[4]||line[4]==' ')){
        for(i=5;line[4]&&line[i];i++)if(line[i]<'0'||line[i]>'9')return shfail("exit",BADNUM);
        flow=3;return line[4]?atoi(line+5):status;
    }
    if(!strcmp(line,"set -x")||!strcmp(line,"set +x")){
        trace=line[4]=='-';return 0;
    }
    if(!strcmp(line,"set -u")||!strcmp(line,"set +u")){
        strict=line[4]=='-';return 0;
    }
    if(!strcmp(line,"set")||!strcmp(line,"export")) {
        for(i=0;i<NVARS;i++)if(*vars[i]&&attributes[i]!=2&&(*line==115||attributes[i])){text(vars[i]);emit(10);}
        return 0;
    }
    if(!strncmp(line,"unset ",6)){
        p=line+6;
        while(*p){
            char *next=split(p);
            i=slotOf(p,strlen(p));
            if(i==23){vars[23][5]=0;attributes[23]=0;}
            else if(i<23)releaseVar(i);
            p=next;
        }
        return 0;
    }
#pragma code-name ("SHX")
    if(!strcmp(line,"shift")) {
        if(!argc)return shfail("shift",BADSHIFT);
        for(i=1;i<argc;i++)strcpy(params[i],params[i+1]);
        params[argc--][0]=0;return 0;
    }
    if(!strncmp(line,"trap ",5)) {
        p=strrchr(line,' ');
        if(p<=line+5||(strcmp(p+1,"INT")&&strcmp(p+1,"2")))return shfail("trap",BADTRAP);
        *p=0;
        if(strlen(line+5)>=sizeof(onint))return 1;
        strcpy(onint,!strcmp(line+5,"-")?"":line+5);return 0;
    }
    return lastBuiltin();
}
#pragma code-name ("SHX")
static u8 lastBuiltin(void){
    char *p;
    u8 i;
    if(!strncmp(line,"set --",6)&&(!line[6]||line[6]==' ')) {
        argc=0;p=skipspace(line+6);
        while(*p) {
            char *next=split(p);
            if(argc==9||strlen(p)>=48)return 1;
            strcpy(params[++argc],p);p=next;
        }
        for(i=argc+1;i<=9;i++)params[i][0]=0;
        return 0;
    }
    if(!strncmp(line,"set -",5)||!strncmp(line,"set +",5))return shfail("set",BADOPT);
    if(!strcmp(line,"return")||!strncmp(line,"return ",7)){
        flow=3;return line[6]?atoi(line+7):status;
    }
    return 255;
}
#pragma code-name ("SH")
#pragma rodata-name ("SHR")
#pragma bss-name ("SHELLSTATE")
