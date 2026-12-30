extern u16 modeNode(u16);
extern u32 nodeSize(u16);
/* Private strings are NUL separated with a second NUL terminator.
 * The overlay scratch area is discarded before restoring PROC. */
extern char vars[24][48];
extern u8 attributes[24];
#define STAGE ((char*)0xb000)
#define LIST ((char*)0xb500)
#define ARGS ((char*)0xb700)
#define PARAM(i) (*(u16*)(0x9f10+2*(i)))
/* Validate the full vector before committing a change. The word
 * array fits between libc scratch and the process heap metadata. */
#define ENV_VECTOR ((char**)0x9da8)
static u8 commitEnv(void){
    char *s=LIST;
    u8 n=0;
    while(*s){
        if(++n>32)return ERROR;
        s+=strlen(s)+1;
    }
    memset(ENV_BASE,0,512);
    memcpy(ENV_BASE,LIST,s-LIST+1);
    s=ENV_BASE;n=0;
    while(*s){
        ENV_VECTOR[n++]=s;
        s+=strlen(s)+1;
    }
    ENV_VECTOR[n]=0;
    return 0;
}
static u8 copyExports(void){
    u8 i;
    char *p,*end=LIST;
    auxblock(1,0,0x84,STAGE);
    auxblock(1,0,0x86,STAGE+512);
    memcpy(STAGE+1024,(char*)vars+1024,128);
    for(i=0;i<24;i++)if(attributes[i]==1){
        p=STAGE+48*i;
        if(!*p)continue;
        if(end+strlen(p)+1>=LIST+512)return ERROR;
        strcpy(end,p);
        end+=strlen(p)+1;
    }
    *end=0;
    return commitEnv();
}
/* A native automatic array lives on page one. The scheduler has
 * already copied that page out before reusing the hardware stack. */
static char *translate(char *p){
    if((u16)p>0x10cu+REG(0x9f01) && (u16)p<0x200)return p+0x9d00u;
    return p;
}
static u8 validString(char *s){
    if((u16)s>=0x9e00 && (u16)s<0x9f00){
        while((u16)s<0x9f00)if(!*s++)return 1;
        return 0;
    }
    if((u16)s<0x8000u)return 0;
    while((u16)s<0x9da0u)if(!*s++)return 1;
    return 0;
}
static u8 editEnv(u8 op){
    char *name=(char*)PARAM(0),*value=(char*)PARAM(1);
    char *s=ENV_BASE,*out=LIST,*eq;
    u16 len,n;
    name=translate(name);value=translate(value);
    if(!validString(name)||!*name)return ERROR;
    eq=strchr(name,'=');
    if(op==74){
        if(!eq)return ERROR;
        value=eq+1;
    }else if(eq)return ERROR;
    len=eq?eq-name:strlen(name);
    if(!len || len>=511)return ERROR;
    while(s<ENV_BASE+512 && *s){
        for(n=0;s+n<ENV_BASE+512 && s[n];n++);
        if(s+n>=ENV_BASE+512)return ERROR;
        if(n>len && s[len]=='=' && !strncmp(name,s,len)){
            if(op==71){PARAM(0)=(u16)(s+len+1);return 0;}
            if(op==72 && !PARAM(2))return 0;
        }else{
            memcpy(out,s,n+1);
            out+=n+1;
        }
        s+=n+1;
    }
    if(op==71 || s>=ENV_BASE+512)return ERROR;
    if(op!=73){
        if(!validString(value)||len+strlen(value)+3>512-(out-LIST))return ERROR;
        memcpy(out,name,len);
        out+=len;*out++='=';
        strcpy(out,value);out+=strlen(value)+1;
    }
    *out=0;
    return commitEnv();
}
/* Translate a native pointer vector to the bounded launch ABI. */
static u8 vector(char **v,char *p,u16 size,u8 args){
    char *s,*end=p+size,*start=p;
    u16 n;
    u16 last=0x9d9f;
    u8 entries=0;
    if(!v){*p=0;return 1;}
    v=(char**)translate((char*)v);
    if(v==ENV_VECTOR)last=0x9deb;
    if((u16)v>=0x9e00 && (u16)v<0x9f00)last=0x9eff;
    if(args && (u16)v>=0x8000 && (u16)v<last && *v)v++;
    while((u16)v>=0x8000 && (u16)v<last){
        s=translate(*v++);
        if(!s){*p=0;return 1;}
        if(!validString(s))return 0;
        n=strlen(s);
        if(!args && (++entries>32 || !strchr(s,'=')))return 0;
        if(args && p!=start)*p++=' ';
        if(n+(args?1:2)>end-p)return 0;
        strcpy(p,s);p+=n;
        if(!args)p++;
    }
    return 0;
}
static u8 execArgs(void);
static u8 autoBody(u16 ino,u8 commit);
static u8 autoLoad(u16 ino,u8 commit){
    u8 i;
    for(i=0;i<5;i++)
        if(!io(1,swapStart-68+i,(void*)(0xae00u+512u*i)))return ERROR;
    return ino?autoBody(ino,commit):execArgs();
}
#pragma code-name(push,"RELOC")
static u8 execArgs(void){
    char *path=translate((char*)PARAM(0));
    Exec h;
    u16 ino;
    RSIZE=0;
    if(!validString(path)||strlen(path)>47)return ERROR;
    ino=fs->find(path);
    if(!ino || !(modeNode(ino)&0111) || !executable(ino,&h) ||
        (!(h.flags&A_AUTO) && !bankHeader(&h) && (h.flags>3 || h.flags==2 || h.syms ||
        (u32)h.codeSize+h.data+h.bss>7424 || nodeSize(ino)>7696)))return ERROR;
    /* Keep both vectors outside the relocation overlay until commit. */
    if(!vector((char**)PARAM(1),(char*)0xbd00,160,1)||
       !vector((char**)PARAM(2),(char*)0xbb00,512,0))return ERROR;
    memmove(PATH,path,strlen(path)+1);
    if((h.flags&A_AUTO) && autoBody(ino,0))return ERROR;
    RINO=ino;
    /* Only the now-returned tail of the overlay overlaps LIST. */
    memcpy(LIST,(void*)0xbb00,512);
    if(commitEnv())return ERROR;
    memcpy(EXEC_ARGS,(void*)0xbd00,160);
    return 0;
}
#pragma code-name(pop)
static u8 openFifo(u8 task,u16 node,u8 writing){
    u8 i,j=PIPES,d;
    for(i=0;i<PIPES;i++){
        if(!rings[i].readers&&!rings[i].writers)j=i;
        else if(fifoNodes[i]==node)break;
    }
    if(i==PIPES){
        if(j==PIPES)return ERROR;
        i=j;
        fifoNodes[i]=node;seenWriter[i]=0;
        rings[i].in=rings[i].out=0;
    }
    d=attach(task,writing?WRITER:READER,i);
    if(d==ERROR)return ERROR;
    if(writing){rings[i].writers++;seenWriter[i]=1;}else rings[i].readers++;
    return d;
}
/* A BRK module is loaded only from resident code. Stage the read so an
 * I/O error cannot expose half an instruction stream. The scheduler saves
 * the complete window, including changes made by the currently active bank. */
/* Isolate BRK 81 in the first service block. Failed reads leave the
 * window invalid. MP1 checks the return status before entering it. */
#pragma code-name(push,"MPMAP")
/* Direct calls use the same mounted-volume dispatch as the VFS table. */
extern u16 nodeRead(u16,u32,void *,u16);
u8 mapProgramBank(void){
    Exec h;
    u16 ino=*(u16*)(IMAGE+6);
    u16 bank=ARG,bytes=2048,got;
    if(!ino || !executable(ino,&h) || (!(h.flags&A_AUTO) && !bankHeader(&h)) ||
       !(modeNode(ino)&0111))return ERROR;
    /* Legacy MP1 only defines ARG. Large images use ARG and COUNT. */
    if(h.flags&A_AUTO){
        if(bank>=(h.reloc>>11))return ERROR;
        return nodeRead(ino,16UL+h.codeSize+h.data+h.syms+2048UL*bank,
                        (void*)0x9000,2048)==2048?0:ERROR;
    }
    if(h.syms){
        /* Bits 7..5 request 1..4 sectors for a known zero suffix.
         * The header displaces every bank by 16 bytes. Restore the
         * original index before returning to the cache dispatcher. */
        if(COUNT&128){
            bytes=496+((u16)(COUNT&96)<<4);
            COUNT&=31;
        }
        bank=*(u16*)0x9f04;
    }
    if(bank>=((h.syms<<5)|(h.reloc>>11)))return ERROR;
    if(ino<16384)streaming=1;
    got=nodeRead(ino,4112UL+2048UL*bank,(void*)0x9000,bytes);
    streaming=0;
    if(got!=bytes)return ERROR;
    if(bytes!=2048)memset((u8*)0x9000+bytes,0,2048-bytes);

    return 0;
}
#pragma code-name(pop)
static u8 posixCall(void);
u8 __fastcall__ extraBody(u8 op){
    u8 i,group;
    switch(op){
    case 92:return autoLoad(RINO,1);
    case 81:return mapProgramBank();
    case 63:case 91:
        for(i=0;i<(ARG==10?7:5);i++)
            if(!io(1,swapStart-56+i,(void*)(0xae00u+512u*i)))return ERROR;
        return posixCall();
    case 0:return copyExports();
    case 5:return openFifo(pid,fs->find(PATH),ARG);
    case 80:
        i=redirectTask;
        if(stdinNode && (modeNode(stdinNode)&0170000)==0010000){
            if(openFifo(i,stdinNode,0)!=0)return ERROR;
        }else if(attach(i,stdinNode?FILEIN:INPUT,stdinNode)!=0)return ERROR;
        if(fifoOut){
            if(openFifo(i,fifoOut,1)!=1)return ERROR;
        }else attach(i,OUTPUT,0);
        attach(i,OUTPUT,0);
        return 0;
    case 71:case 72:case 73:case 74:
        return CEILING==0x9b?editEnv(op):ERROR;
    case 75:return CEILING==0x9b?autoLoad(0,0):ERROR;
    case 76:return groups[pid];
    case 77:
        i=ARG?lookupPid(ARG):pid;
        if(i==ERROR || (i!=pid && tasks[i].parent!=pid+1))return ERROR;
        group=COUNT?COUNT:publicPid[i];
        if(group!=publicPid[i]){
            u8 k;
            for(k=0;k<maxproc;k++)if(tasks[k].state&&groups[k]==group)break;
            if(k==maxproc)return ERROR;
        }
        groups[i]=group;
        return 0;
    case 78:return validPath()&&fs->create(PATH,2)?0:ERROR;
    }
    return ERROR;
}
