/* Local 65C02 cleanup for PCC assembly only. Keep label definitions even
 * after shortening a branch. No rule increases the encoded distance. */
static char known[3][16];  /* Immediate operands or the special X=SP marker. */
static u8 flags, unreachable;

static void barrier(void)
{
    known[0][0]=known[1][0]=known[2][0]=0;
    flags=3;                     /* No known source for N and Z. */
}

static u8 regno(char c)
{
    return c=='a'?0:c=='x'?1:2;
}

/* Return true if the following instruction unconditionally replaces N/Z
 * without inspecting them. No look-through across labels or directives. */
static u8 newFlags(char *p)
{
    return !strncmp(p,"ld",2) || !strncmp(p,"tsx\n",4) ||
           !strncmp(p,"cmp ",4) || !strncmp(p,"ora ",4) ||
           !strncmp(p,"and ",4) || !strncmp(p,"eor ",4);
}

static u8 redundant(char *p, char *next)
{
    u8 r;
    char *value;
    if(!strcmp(p,"tsx")){
        if(known[1][0]=='S' && (flags==1 || newFlags(next)))return 1;
        strcpy(known[1],"S");flags=1;
    }else if(p[0]=='l' && p[1]=='d' && p[3]==' '){
        r=regno(p[2]);
        value=p+4;
        if(*value=='#' && strlen(value)<16){
            if(!strcmp(known[r],value) && (flags==r || newFlags(next)))return 1;
            strcpy(known[r],value);
        }else known[r][0]=0;
        flags=r;
    }else if(p[0]=='s' && p[1]=='t' && p[3]==' '){
        /* STA/STX/STY/STZ preserve registers and flags in PCC code. */
    }else if(!strcmp(p,"clc") || !strcmp(p,"sec")){
        /* Carry is never inferred or eliminated. */
    }else if(!strcmp(p,"tay") || !strcmp(p,"tax") ||
             !strcmp(p,"tya") || !strcmp(p,"txa")){
        r=regno(p[2]);
        value=known[regno(p[1])];
        if(*value && *value!='S' && !strcmp(known[r],value) &&
           (flags==r || newFlags(next)))return 1;
        if(*value=='S')known[r][0]=0;
        else strcpy(known[r],value);
        flags=r;
    }else if(!strncmp(p,"cmp ",4) || !strncmp(p,"cpx ",4) ||
             !strncmp(p,"cpy ",4) || !strncmp(p,"inc ",4) ||
             !strncmp(p,"dec ",4)){
        flags=3;
    }else if(!strncmp(p,"adc ",4) || !strncmp(p,"sbc ",4) ||
             !strncmp(p,"ora ",4) || !strncmp(p,"eor ",4) ||
             !strncmp(p,"and ",4)){
        known[0][0]=0;flags=0;
    }else barrier(); /* Includes stack changes, calls and control flow. */
    return 0;
}

/* Conservative upper bound of three bytes per instruction. Require a
 * complete local label in this window. Data and directives stop the scan. */
static u8 nearby(char *p,char *target,u16 len)
{
    char *e;
    u8 count=0;
    while((e=strchr(p,'\n'))!=0){
        if(e>p && e[-1]==':'){
            if(e-p==len+1 && !strncmp(p,target,len))return 1;
        }else if(*p<'a'||*p>'z'||++count>42)return 0;
        p=e+1;
    }
    return 0;
}

static char *inverse(char *op)
{
    if(!strncmp(op,"bne ",4))return "beq ";
    if(!strncmp(op,"beq ",4))return "bne ";
    if(!strncmp(op,"bmi ",4))return "bpl ";
    if(!strncmp(op,"bpl ",4))return "bmi ";
    if(!strncmp(op,"bcc ",4))return "bcs ";
    if(!strncmp(op,"bcs ",4))return "bcc ";
    return 0;
}

/* Keep the skipped label in case another branch targets it. */
static u8 shorten(char *op,char *next)
{
    char *inv,*end,*label;
    u16 len;
    if(strncmp(next,"jmp .",5) || !(inv=inverse(op)))return 0;
    end=strchr(next,'\n');
    if(!end)return 0;
    label=end+1;
    len=strlen(op+4);
    if(strncmp(label,op+4,len) || label[len]!=':' || label[len+1]!='\n')return 0;
    if(!nearby(label,next+4,end-next-4))return 0;
    out(inv);emitC2(next+4,end-next-3);
    cur=label;
    barrier();
    return 1;
}

static u8 rewrite(void)
{
    char *p=cur,*end=strchr(p,'\n'),*next;
    u16 len;
    if(!end){unreachable=0;barrier();return 0;}
    len=end-p;next=end+1;
    if(!len || *p<'a' || *p>'z' || end[-1]==':'){
        unreachable=0;barrier();return 0;
    }
    if(unreachable){cur=next;return 1;}
    *end=0;
    if(*p=='b' && shorten(p,next))return 1;
    if(!strncmp(p,"jmp .",5) && !strncmp(next,p+4,len-4) &&
       next[len-4]==':' && next[len-3]=='\n'){
        cur=next;barrier();return 1;
    }
    if(redundant(p,next)){cur=next;return 1;}
    unreachable=!strncmp(p,"jmp ",4) || !strcmp(p,"rts") || !strncmp(p,"bra ",4);
    *end='\n';
    emitC2(p,len+1);cur=next;
    return 1;
}
