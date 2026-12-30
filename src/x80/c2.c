/*
 * Final instruction selection for native K&R PCC on the 65C02.
 *
 * The small and paged tree generators have the same instruction vocabulary.
 * Match only complete generator sequences. A failed match emits nothing and
 * the caller rewinds to the original instruction. There is no code motion
 * across an unknown instruction, label, call or indirect access.
 *
 * The expression ABI returns low/high bytes in A/X. Y, flags and $28:$29
 * are scratch. All stack operands are relative to the *original* TSX, so
 * removing a PHX/PHA pair subtracts two from subsequent frame displacements.
 */
#include "lib.h"
#include <string.h>
#include <setjmp.h>

#define INPUT "/tmp/.pcc.s"
#define TEMP "/tmp/.ca.s"
#define WINDOW ((char *)0x7100)   /* old IR, 2 blocks plus NUL */
#define BLOCK ((char *)0x0a00)
#define SHORT ((char *)0x0f00)
#define LENGTH (*(u8 *)0x7500)
#define PUSH "phx\npha\n"
#define POP "ply\nsty $28\nply\nsty $29\n"
#define RESTORE "sta $28\nstx $29\npla\nplx\n"
#define INDIRECT "sta $28\nstx $29\n"
#define BYTE_READ "ldx #0\nlda ($28)\n"
#define WORD_READ "ldy #1\nlda ($28),y\ntax\nlda ($28)\n"
#define BYTE_WRITE "sta ($28)\nldx #0\n"
#define WORD_WRITE "sta ($28)\npha\ntxa\nldy #1\nsta ($28),y\npla\n"
#define MATH(op) op " $28\npha\ntxa\n" op " $29\ntax\npla\n"
#define CALL(name) ".extern _" name "16\njsr _" name "16\n"
#define SHIFT "asl\npha\ntxa\nrol\ntax\npla\n"
#define TEST "stx $28\nora $28\nbne "
#define MATCH(s) (!strncmp(cur,s,sizeof(s)-1))

static char *cur,*outPath;
static u16 src,dst,used,labelId;
static u32 readAt,written;
static jmp_buf abortC2;

static void flushC2(void)
{
    if(!used)return;
    if(!dst){
        if(vol->find(outPath))longjmp(abortC2,1);
        dst=os->save(outPath,BLOCK,used,0);
        if(!dst)longjmp(abortC2,1);
    }else if(vol->write(dst,written,BLOCK,used)!=used)longjmp(abortC2,1);
    written+=used;
    used=0;
}

static void emitC2(char *s,u16 n)
{
    u16 bytes;
    while(n){
        bytes=512-used;
        if(bytes>n)bytes=n;
        memcpy(BLOCK+used,s,bytes);
        used+=bytes;
        if(used==512)flushC2();
        s+=bytes;
        n-=bytes;
    }
}

static void out(char *s){emitC2(s,strlen(s));}
static void numberC2(u16 n)
{
    char digits[6];
    out(utoa(n,digits,10));
}
static void label(char *prefix,u16 id,char *suffix)
{
    out(prefix);numberC2(id);out(suffix);
}
static u8 take(char *s)
{
    u16 len=strlen(s);
    if(strncmp(cur,s,len))return 0;
    cur+=len;
    return 1;
}

/* The generator emits decimal immediates, one byte per instruction. */
static u16 decimal(void)
{
    u16 v=0;
    if(*cur<'0'||*cur>'9')return 256;
    do{
        v=v*10+(*cur++-'0');
        if(v>255)return 256;
    }while(*cur>='0'&&*cur<='9');
    return *cur++=='\n'?v:256;
}

enum { CONSTANT, LOCAL, GLOBAL };
typedef struct {
    u8 kind,width,lo,hi;
    char *name;
    u8 len;
} Operand;
static Operand lhs,rhs,target,base;

static u8 address(Operand *a,u8 removed)
{
    u16 off;
    char *end;
    a->width=2;
    if(take("tsx\ntxa\nclc\nadc #")){
        off=decimal();
        if(off<=removed||off>254||!take("ldx #1\n"))return 0;
        a->lo=off-removed;
        a->kind=LOCAL;
        return 1;
    }
    if(!take("lda #<"))return 0;
    a->kind=GLOBAL;
    a->name=cur;
    end=strchr(cur,'\n');
    if(!end||end==cur||end-cur>12)return 0;
    a->len=end-cur;
    cur=end+1;
    if(!take("ldx #>")||strncmp(cur,a->name,a->len))return 0;
    cur+=a->len;
    return *cur++=='\n';
}

static u8 fetch(Operand *a)
{
    if(!take(INDIRECT))return 0;
    if(take(BYTE_READ)){a->width=1;return 1;}
    return take(WORD_READ);
}

static u8 atom(Operand *a,u8 removed)
{
    u16 lo,hi;
    if(MATCH("lda #")&&cur[5]!='<'){
        cur+=5;
        lo=decimal();
        if(lo>255||!take("ldx #"))return 0;
        hi=decimal();
        if(hi>255)return 0;
        a->kind=CONSTANT;
        a->width=2;
        a->lo=lo;a->hi=hi;
        return 1;
    }
    return address(a,removed)&&fetch(a);
}

/* While X holds SP, both bytes can be addressed directly. Absolute
 * symbol+1 remains a word relocation, including across page boundaries. */
static void ins(char *opcode,Operand *a,u8 high)
{
    out(opcode);
    if(high&&a->width==1)out("#0");
    else if(a->kind==LOCAL){
        numberC2(256u+a->lo+high);out(",x");
    }else if(a->kind==GLOBAL){
        emitC2(a->name,a->len);
        if(high)out("+1");
    }else{
        out("#");numberC2(high?a->hi:a->lo);
    }
    out("\n");
}

static void indexStack(Operand *a)
{
    if(a->kind==LOCAL)out("tsx\n");
}

static void load(Operand *a)
{
    indexStack(a);
    if(a->kind==LOCAL&&a->width==2){
        ins("ldy ",a,0);ins("lda ",a,1);
        out("tax\ntya\n");
    }else{
        ins("lda ",a,0);ins("ldx ",a,1);
    }
}

/* A new literal or frame-address calculation overwrites both registers.
 * The loop-back edge also has no incoming expression value. */
static u8 dead(void)
{
    return MATCH("lda #")||MATCH("tsx\ntxa\nclc\nadc #")||MATCH("jmp .w")||
           (MATCH(".c")&&cur[2]>='0'&&cur[2]<='9');
}

static u8 store(Operand *a)
{
    if(take(POP BYTE_WRITE)){a->width=1;return 1;}
    if(take(POP WORD_WRITE)){a->width=2;return 1;}
    return 0;
}

static void assign(void)
{
    u8 discard=dead();
    if(target.kind==LOCAL||rhs.kind==LOCAL)out("tsx\n");
    /* STZ preserves A and flags. Require a discarded expression. */
    if(discard && rhs.kind==CONSTANT && !rhs.lo && !rhs.hi){
        ins("stz ",&target,0);
        if(target.width==2)ins("stz ",&target,1);
        return;
    }
    ins("lda ",&rhs,0);
    ins("sta ",&target,0);
    if(target.width==1){
        if(!discard)out("ldx #0\n");
    }else{
        if(!discard)out("tay\n");
        ins("lda ",&rhs,1);ins("sta ",&target,1);
        if(!discard)out("tax\ntya\n");
    }
}

/* Only unit steps use INC/DEC. Pointer steps of two keep full precision.
 * Prefix and postfix expressions must still produce the correct A/X. */
static u8 update(void)
{
    u8 post=take("sta $2c\nstx $2d\n");
    u8 inc=take("clc\nadc #1\npha\ntxa\nadc #0\ntax\npla\n");
    u8 width=target.width,discard;
    if(!inc&&width==2&&take("clc\nadc #2\npha\ntxa\nadc #0\ntax\npla\n")){
        if(!take(POP WORD_WRITE))return 0;
        if(post&&!take("lda $2c\nldx $2d\n"))return 0;
        indexStack(&target);
        ins("lda ",&target,0);
        if(post)out("tay\n");
        out("clc\nadc #2\n");
        ins("sta ",&target,0);
        if(!post)out("tay\n");
        ins("lda ",&target,1);
        if(post){
            label("bcc .q",++labelId,"\n");
            ins("inc ",&target,1);
            label(".q",labelId,":\n");
        }else{
            out("adc #0\n");
            ins("sta ",&target,1);
        }
        out("tax\ntya\n");
        return 1;
    }
    if(!inc&&!take("sec\nsbc #1\npha\ntxa\nsbc #0\ntax\npla\n"))return 0;
    if(!store(&target)||target.width!=width)return 0;
    if(post&&!take("lda $2c\nldx $2d\n"))return 0;
    discard=dead();
    indexStack(&target);
    if(post&&!discard){
        ins("lda ",&target,0);
        if(width==2)ins("ldy ",&target,1);
    }
    if(width==1)ins(inc?"inc ":"dec ",&target,0);
    else{
        ++labelId;
        if(inc)ins("inc ",&target,0);
        else if(post&&!discard)out("cmp #0\n");
        else ins("lda ",&target,0);
        label("bne .q",labelId,"\n");
        ins(inc?"inc ":"dec ",&target,1);
        label(".q",labelId,":\n");
        if(!inc)ins("dec ",&target,0);
    }
    if(!discard){
        if(!post){
            ins("lda ",&target,0);
            if(width==2)ins("ldy ",&target,1);
        }
        out(width==2?"phy\nplx\n":"ldx #0\n");
    }
    return 1;
}

static char *arithmetic(void)
{
    if(take("clc\n" MATH("adc")))return "adc ";
    if(take("sec\n" MATH("sbc")))return "sbc ";
    if(take(MATH("and")))return "and ";
    if(take(MATH("ora")))return "ora ";
    if(take(MATH("eor")))return "eor ";
    return 0;
}

/* Use one TSX for a complete scalar operation. Neither TAY nor an
 * intervening load/store modifies the carry between the two bytes. */
static void compute(char *op,u8 save)
{
    u8 high,discard=save&&dead();
    if(lhs.kind==LOCAL||rhs.kind==LOCAL||(save&&target.kind==LOCAL))out("tsx\n");
    /* The low byte of a masked word cannot carry into the high byte.
     * Retain X as stack index until the last memory operation. */
    if(rhs.kind==CONSTANT && op[0]=='a' && op[1]=='n' && !rhs.hi){
        ins("lda ",&lhs,0);
        if(rhs.lo!=255)ins("and ",&rhs,0);
        if(save){ins("sta ",&target,0);ins("stz ",&target,1);}
        if(!discard)out("ldx #0\n");
        return;
    }
    if(rhs.kind==CONSTANT && !rhs.lo && !rhs.hi && op[1]!='n'){
        if(save){rhs=lhs;assign();}
        else load(&lhs);
        return;
    }
    if(op[1]=='d')out("clc\n");
    if(op[0]=='s')out("sec\n");
    for(high=0;high<2;high++){
        ins("lda ",&lhs,high);
        ins(op,&rhs,high);
        if(save)ins("sta ",&target,high);
        if(!high&&!discard)out("tay\n");
    }
    if(!discard)out("tax\ntya\n");
}

/* Fuse a comparison with the generator's long conditional branch.
 * Its .t label always skips just the following absolute jump. A reversed
 * subtraction handles > and <= without a second test for equality. */
static u8 comparison(void)
{
    char *branch,*end;
    Operand *a=&lhs,*b=&rhs;
    u8 reverse=0,sign=0,eq=0;
    if(take(CALL("lt"))){branch="bmi ";sign=1;}
    else if(take(CALL("ge"))){branch="bpl ";sign=1;}
    else if(take(CALL("gt"))){branch="bmi ";sign=reverse=1;}
    else if(take(CALL("le"))){branch="bpl ";sign=reverse=1;}
    else if(take(CALL("ult")))branch="bcc ";
    else if(take(CALL("uge")))branch="bcs ";
    else if(take(CALL("ugt"))){branch="bcc ";reverse=1;}
    else if(take(CALL("ule"))){branch="bcs ";reverse=1;}
    else if(take(CALL("eq"))){branch="beq ";eq=1;}
    else if(take(CALL("ne"))){branch="bne ";eq=1;}
    else return 0;
    if(!take(TEST)||!MATCH(".t"))return 0;
    end=strchr(cur,'\n');
    if(!end)return 0;
    if(reverse){a=&rhs;b=&lhs;}
    if(a->kind==LOCAL||b->kind==LOCAL)out("tsx\n");
    /* Equality is symmetric. Signed order is specialized only for
     * x < 0 and x >= 0 after the existing operand reversal. */
    if(eq && a->kind==CONSTANT && !a->lo && !a->hi){a=&rhs;b=&lhs;}
    if(b->kind==CONSTANT && !b->lo && !b->hi && (eq||sign)){
        if(eq){
            ins("lda ",a,0);
            if(a->width==2)ins("ora ",a,1);
        }else ins("lda ",a,1);
        out(branch);emitC2(cur,end-cur+1);cur=end+1;
        return 1;
    }
    ins("lda ",a,0);
    if(eq){
        ins("eor ",b,0);out("sta $28\n");
        ins("lda ",a,1);ins("eor ",b,1);out("ora $28\n");
    }else{
        ins("cmp ",b,0);
        ins("lda ",a,1);ins("sbc ",b,1);
        if(sign){
            ++labelId;
            label("bvc .q",labelId,"\neor #128\n");
            label(".q",labelId,":\n");
        }
    }
    out(branch);emitC2(cur,end-cur+1);cur=end+1;
    return 1;
}

/* Signed C division rounds towards zero. Bias negative values first.
 * The sign of a nonzero signed remainder follows the dividend. */
static void divide(u8 shift,u8 sign,u8 remainder)
{
    u8 mask=(1u<<shift)-1;
    if(sign&&shift){
        ++labelId;
        out("cpx #128\n");
        label("bcc .q",labelId,"\n");
        if(remainder){
            label("ora #",255-mask,"\nldx #255\n");
            /* Negative exact multiples have zero remainder too. */
            label("cmp #",256-mask-1,"\n");
            label("bne .q",++labelId,"\n");
            out("lda #0\n");
            label(".q",labelId-1,":\n");
        }else{
            label("clc\nadc #",mask,"\ntay\ntxa\nadc #0\ntax\ntya\n");
            label(".q",labelId,":\n");
        }
    }
    if(remainder){
        label("and #",mask,"\nldx #0\n");
        if(sign&&shift)label(".q",labelId,":\n");
        return;
    }
    while(shift--){
        out(sign?"tay\ncpx #128\ntxa\nror\ntax\ntya\nror\n":
                 "tay\ntxa\nlsr\ntax\ntya\nror\n");
    }
}

static void scale(u8 n,u8 add)
{
    if(add)out("sta $28\nstx $29\n");
    while(n--)out("asl\ntay\ntxa\nrol\ntax\ntya\n");
    if(add==2)out("sec\nsbc $28\ntay\ntxa\nsbc $29\ntax\ntya\n");
    else if(add)out("clc\nadc $28\ntay\ntxa\nadc $29\ntax\ntya\n");
}

/* Inline short constant cases. Larger factors stay in the shared runtime
 * to avoid inflating code and the frame footprint of small X80 programs. */
static u8 strength(void)
{
    u8 k=rhs.lo,shift=0,add=0,sign=0,rem=0;
    if(rhs.kind!=CONSTANT||rhs.hi)return 0;
    if(take(CALL("mul"))){
        if(!k){out("lda #0\nldx #0\n");return 1;}
        if(k==7){add=2;k=8;}
        if(k==3||k==5||k==9){add=1;k--;}
        if(k!=1&&k!=2&&k!=4&&k!=8)return 0;
        while(k>1){++shift;k>>=1;}
        load(&lhs);scale(shift,add);
        return 1;
    }
    if(k==8&&take(CALL("shl"))){
        indexStack(&lhs);ins("lda ",&lhs,0);out("tax\nlda #0\n");return 1;
    }
    if(k<=3&&take(CALL("shl"))){
        load(&lhs);scale(k,0);return 1;
    }
    if((k==8||k<=3)&&(take(CALL("ushr"))||(sign=take(CALL("shr"))))){
        if(k==8){
            indexStack(&lhs);ins("lda ",&lhs,1);out("ldx #0\n");
            if(sign){
                label("cmp #128\nbcc .q",++labelId,"\ndex\n");
                label(".q",labelId,":\n");
            }
        }else{
            load(&lhs);
            while(k--)out(sign?"tay\ncpx #128\ntxa\nror\ntax\ntya\nror\n":
                               "tay\ntxa\nlsr\ntax\ntya\nror\n");
        }
        return 1;
    }
    if(!k||(k&(k-1)))return 0;
    while(k>1){++shift;k>>=1;}
    if(take(CALL("mod")))sign=rem=1;
    else if(take(CALL("umod")))rem=1;
    else if(take(CALL("div")))sign=1;
    else if(!take(CALL("udiv")))return 0;
    if(!rem&&shift>3)return 0;
    load(&lhs);divide(shift,sign,rem);
    return 1;
}

/* The generator emits this expression for array subscripts. An actual
 * automatic array lives entirely on the hardware stack. Only for a
 * dereference of that object can we omit the high address arithmetic.
 * Passing an address to a caller still uses the full 16-bit path. */
static void frameRead(u8 twice,u8 width)
{
    out("tsx\n");
    ins("lda ",&rhs,0);
    if(twice)out("asl\n");
    out("stx $28\nclc\nadc $28\ntax\n");
    if(width==1){
        ins("lda ",&base,0);out("ldx #0\n");
    }else{
        ins("ldy ",&base,0);ins("lda ",&base,1);
        out("tax\ntya\n");
    }
}

/* Sum a side-effect-free expression without ever materializing the
 * address or the old accumulator on the hardware stack. */
static void addResult(void)
{
    u8 discard=dead();
    out("stx $29\n");
    indexStack(&target);
    out("clc\n");
    ins("adc ",&target,0);ins("sta ",&target,0);
    if(!discard)out("tay\n");
    out("lda $29\n");
    ins("adc ",&target,1);ins("sta ",&target,1);
    if(!discard)out("tax\ntya\n");
}

#define SUM_END RESTORE "clc\n" MATH("adc") POP WORD_WRITE
static u8 accumulate(void)
{
    u8 twice=take(SHIFT);
    char *start,*op;
    if(!take(PUSH))return 0;
    start=cur;
    if(!twice&&atom(&lhs,6)&&take(POP)){
        op=arithmetic();
        if(op&&take(SUM_END)){
            /* A byte mask makes the high byte of the RHS known zero. */
            if(*op=='a'&&op[1]=='n'&&rhs.kind==CONSTANT&&!rhs.hi){
                if(lhs.kind==LOCAL||target.kind==LOCAL)out("tsx\n");
                ins("lda ",&lhs,0);ins("and ",&rhs,0);
                if(dead()){
                    out("clc\n");ins("adc ",&target,0);ins("sta ",&target,0);
                    label("bcc .q",++labelId,"\n");ins("inc ",&target,1);
                    label(".q",labelId,":\n");
                    return 1;
                }
                out("ldx #0\n");
            }else compute(op,0);
            addResult();
            return 1;
        }
    }
    cur=start;
    if(!address(&base,6)||base.kind!=LOCAL||
       !take(POP "clc\n" MATH("adc"))||!fetch(&base)||!take(SUM_END))return 0;
    frameRead(twice,base.width);
    addResult();
    return 1;
}

/* Recognize the complete post-increment pointer and accumulator sequence. */
static u8 indirectSum(void)
{
    u8 width,step;
    if(!address(&base,4)||!take(PUSH INDIRECT WORD_READ "sta $2c\nstx $2d\nclc\n"))return 0;
    if(take("adc #2\n"))step=2;
    else if(take("adc #1\n"))step=1;
    else return 0;
    if(!take("pha\ntxa\nadc #0\ntax\npla\n" POP WORD_WRITE "lda $2c\nldx $2d\n" INDIRECT))return 0;
    if(take(WORD_READ))width=2;
    else if(take(BYTE_READ))width=1;
    else return 0;
    if(!take(SUM_END))return 0;
    /* Capture the old pointer, then increment in memory. Carry into
     * the high byte is required even for a one-byte access. */
    indexStack(&base);
    ins("lda ",&base,1);out("sta $29\n");
    ins("lda ",&base,0);out("sta $28\n");
    label("clc\nadc #",step,"\n");ins("sta ",&base,0);
    label("bcc .q",++labelId,"\n");ins("inc ",&base,1);
    label(".q",labelId,":\n");
    out(width==2?WORD_READ:BYTE_READ);
    addResult();
    return 1;
}

/* Reject unrecognized right sides rather than changing the depth of a call. */
static u8 assignment(void)
{
    char *op,*start;
    if(!address(&target,0)||!take(PUSH))return 0;
    start=cur;
    if(fetch(&target)){
        if(!take(PUSH))return update();
        if(target.width!=2)return 0;
        start=cur;
        if(!atom(&rhs,4)){cur=start;return indirectSum();}
        if(!take(RESTORE))return accumulate();
        op=arithmetic();
        if(!op||!take(POP WORD_WRITE))return 0;
        lhs=target;
        compute(op,1);
        return 1;
    }
    cur=start;
    if(!atom(&rhs,2))return 0;
    if(take(PUSH)){
        /* target = lhs op rhs: the two pending words are the destination
         * and the right operand, in that order. */
        if(!atom(&lhs,4)||!take(POP))return 0;
        op=arithmetic();
        if(!op||!take(POP WORD_WRITE))return 0;
        compute(op,1);
        return 1;
    }
    if(!store(&target))return 0;
    assign();
    return 1;
}

/* A pointer or stack array indexed by an int. Compute the byte address
 * once. Both an address-only expression and a following fetch are valid. */
static u8 indexed(void)
{
    u8 twice=take(SHIFT);
    if(!take(PUSH))return 0;
    if(!address(&base,2)||!take(POP "clc\n" MATH("adc")))return 0;
    if(base.kind==LOCAL){
        char *end=cur;
        if(fetch(&base)){frameRead(twice,base.width);return 1;}
        cur=end;
    }
    load(&rhs);
    if(twice)scale(1,0);
    if(base.kind==LOCAL){
        /* The complete array lies in page one. X is scratch after
         * scaling, but preserve full arithmetic for escaped addresses. */
        out("stx $29\ntsx\nstx $28\nclc\nadc $28\ntay\nlda $29\nadc #1\ntax\ntya\n");
        label("clc\nadc #",base.lo,"\ntay\ntxa\nadc #0\ntax\ntya\n");
    }else{
        out("clc\nadc #<");emitC2(base.name,base.len);
        out("\ntay\ntxa\nadc #>");emitC2(base.name,base.len);
        out("\ntax\ntya\n");
    }
    return 1;
}

static u8 expression(void)
{
    char *start,*after,*op;
    if(!atom(&rhs,0))return 0;
    start=cur;
    if(take(PUSH)&&atom(&lhs,2)&&take(POP)){
        op=arithmetic();
        if(op){compute(op,0);return 1;}
        after=cur;
        if(comparison())return 1;
        cur=after;
        if(strength())return 1;
    }
    cur=start;
    if(indexed())return 1;
    if(rhs.kind==CONSTANT)return 0;
    cur=start;
    load(&rhs);
    return 1;
}

/* Pushing AX before an address and then restoring it is the generator's
 * special form for assignment from a call that may return twice. */
static u8 callStore(void)
{
    u8 word;
    if(!take(PUSH)||!address(&target,2)||!take(RESTORE))return 0;
    word=take(WORD_WRITE);
    if(!word&&!take(BYTE_WRITE))return 0;
    if(target.kind==LOCAL){
        if(word)out("stx $28\n");
        out("tsx\n");
    }
    ins("sta ",&target,0);
    if(!word)out("ldx #0\n");
    else if(target.kind==GLOBAL)ins("stx ",&target,1);
    else{
        out("tay\nlda $28\n");ins("sta ",&target,1);
        out("tax\ntya\n");
    }
    return 1;
}

static u8 testResult(void)
{
    char *branch,*end;
    u8 sign=0,eq=0;
    if(take(CALL("eq"))){branch="beq ";eq=1;}
    else if(take(CALL("ne"))){branch="bne ";eq=1;}
    else if(take(CALL("lt"))){branch="bmi ";sign=1;}
    else if(take(CALL("ge"))){branch="bpl ";sign=1;}
    else if(take(CALL("ult")))branch="bcc ";
    else if(take(CALL("uge")))branch="bcs ";
    else return 0;
    if(!take(TEST)||!MATCH(".t")||!(end=strchr(cur,'\n')))return 0;
    if(eq)out("eor $28\nsta $28\ntxa\neor $29\nora $28\n");
    else{
        out("cmp $28\ntxa\nsbc $29\n");
        if(sign){
            label("bvc .q",++labelId,"\neor #128\n");
            label(".q",labelId,":\n");
        }
    }
    out(branch);emitC2(cur,end-cur+1);cur=end+1;
    return 1;
}

static u8 rewrite(void)
{
    char *start=cur;
    if(MATCH("tsx\n")||MATCH("lda #")){
        if(assignment())return 1;
        cur=start;
        if(expression())return 1;
    }else if(*cur=='.'){
        if(testResult())return 1;
        cur=start;
        if(take(CALL("not") CALL("not"))){
            if(!MATCH(TEST)){
                out("stx $28\nldx #0\nora $28\n");
                label("beq .q",++labelId,"\nlda #1\n");
                label(".q",labelId,":\n");
            }
            return 1;
        }
    }else if(*cur=='p'){
        if(MATCH(PUSH)&&callStore())return 1;
        cur=start;
        if(take("pha\ntxa\n")){
            char *op=cur;
            if((take("adc $29\n")||take("sbc $29\n")||take("and $29\n")||
                take("ora $29\n")||take("eor $29\n")||take("rol\n")||
                take("adc #0\n")||take("sbc #0\n"))&&take("tax\npla\n")){
                out("tay\ntxa\n");emitC2(op,cur-op-8);out("tax\ntya\n");
                return 1;
            }
        }
    }
    cur=start;
    return 0;
}

/* Two V7 blocks are sufficient for every pattern. Any unrecognized line
 * is copied verbatim, including data directives longer than one window. */
static void optimize(u8 small)
{
    char *end=WINDOW,*line;
    u16 n;
    u8 eof=small,continuation=0;
    if(small){
        memcpy(WINDOW,SHORT,LENGTH);
        end+=LENGTH;
    }
    cur=WINDOW;
    *end=0;
    for(;;){
        if(!eof&&end-cur<=512){
            n=end-cur;
            memmove(WINDOW,cur,n);
            cur=WINDOW;end=cur+n;
            n=vol->read(src,readAt,end,512);
            readAt+=n;end+=n;*end=0;
            if(n!=512){
                if(readAt!=vol->size(src))longjmp(abortC2,1);
                eof=1;
            }
        }
        if(cur==end)break;
        if(!continuation&&rewrite())continue;
        line=strchr(cur,'\n');
        continuation=line==0;
        if(line)line++;else line=end;
        emitC2(cur,line-cur);
        cur=line;
    }
}

int program(int argc,char **argv)
{
    u8 small,i;
    if(argc!=5||strcmp(argv[3],"-T"))return 2;
    small=argv[4][0]==28&&!argv[4][1];
    if(!small&&(strcmp(argv[4],INPUT)||!(src=vol->find(INPUT))))return 2;
    outPath=TEMP;
    if(setjmp(abortC2)){
        if(dst)vol->unlink(outPath,0);
        if(src)vol->unlink(INPUT,0);
        puts80("c2: assembly I/O error");
        return 1;
    }
    optimize(small);
    if(!written&&used&&used<256){
        memcpy(SHORT,BLOCK,used);
        LENGTH=used;
        argv[4][0]=28;argv[4][1]=0;
    }else{
        flushC2();
        strcpy(argv[4],TEMP);
    }
    if(src)vol->unlink(INPUT,0);
    /* Preserve the original output option for the final pass. */
    for(i=2;i<argc;i++)argv[i][-1]=' ';
    os->command="/lib/c2b";os->monitor->m->refresh=7;
    return 0;
}
