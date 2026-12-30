/* Split a contiguous PCC text object at exported definitions. Preserve
 * the order of bytes and symbols, so linking the pieces in order with
 * ld -s gives exactly the same image whenever it fits the loader. */
#include "lib.h"
#include "obj.h"
#include <setjmp.h>
static jmp_buf abortSplit;
static Exec input;
static u16 source,dest,lo,hi,names,limit=12288;
static u32 symOffset,written;
static u8 selected[512],buf[512],made;
static u16 rank[512];
static char file[80];
static char *prefix;
static void fail(const char *msg){
    outs("osplit: ");puts80(msg);longjmp(abortSplit,1);
}
static void readAt(u32 off,u16 n){
    if(vol->read(source,off,buf,n)!=n)fail("short read");
}
static u8 outputBuf[512];
static u16 filled;
static void flushPart(void){
    if(filled&&vol->write(dest,written,outputBuf,filled)!=filled)fail("write");
    written+=filled;filled=0;
}
static void writePart(void *data,u16 n){
    if(n>512-filled)flushPart();
    memcpy(outputBuf+filled,data,n);
    filled+=n;
}
static void filename(u8 number){
    char *p;
    strcpy(file,prefix);
    p=file+strlen(file);
    *p++='0'+number/10;*p++='0'+number%10;
    strcpy(p,".o");
}
static Name65 *symbolAt(u16 i){
    Name65 *s;
    if(!(i&31))readAt(symOffset+i*16,(names-i>32?32:names-i)*16);
    s=((Name65*)buf)+(i&31);
    if(!s->name[0]||s->name[12]||!s->type||!strchr("TtAU",s->type))
        fail("bad symbol");
    if((s->type=='t'||s->type=='T')&&s->value>input.codeSize)fail("bad offset");
    return s;
}
static const u8 mask[8]={1,2,4,8,16,32,64,128};
static void mark(u16 i){
    selected[i>>3]|=mask[i&7];
}
static u8 bits(u8 b){
    u8 n=0;
    while(b){b&=b-1;++n;}
    return n;
}
/* Scan once to count references and once to emit the remapped records.
 * Rank stores the count preceding each byte of the selection bitmap. */
static u16 relocations(u8 output){
    u16 i,id,total=input.reloc/6,count=0,previous=0;
    Rel65 *r;
    for(i=0;i<total;i++){
        if(!(i%85))readAt(16UL+input.codeSize+i*6,(total-i>85?85:total-i)*6);
        r=((Rel65*)buf)+i%85;
        id=r->index|((u16)(r->kind>>2)<<8);
        if(id>=names||(r->kind&3)==3||r->pos>=input.codeSize||r->pos<previous)
            fail("bad relocation");
        previous=r->pos+1;
        if(!(r->kind&3)){
            if(previous==input.codeSize||previous==hi)fail("word across boundary");
            previous++;
        }
        if(r->pos<lo||r->pos>=hi)continue;
        if(!output)mark(id);
        else{
            id=rank[id>>3]+bits(selected[id>>3]&((mask[id&7])-1));
            r->index=id;r->kind=(r->kind&3)|((id>>8)<<2);
            r->pos-=lo;
            writePart(r,6);
        }
        count++;
    }
    return count*6;
}
static void piece(void){
    Exec h;
    Name65 *s;
    u16 i,n,count=0;
    h=input;
    hi=input.codeSize-lo<=limit?input.codeSize:lo;
    memset(selected,0,sizeof(selected));
    if(hi==lo){
        for(i=0;i<names;i++){
            s=symbolAt(i);
            if(s->type=='T'&&s->value>hi&&s->value-lo<=limit)hi=s->value;
        }
        if(hi==lo)fail("no global boundary within limit");
    }
    for(i=0;i<names;i++){
        s=symbolAt(i);
        if(s->type=='T'&&s->value>=lo&&(s->value<hi||hi==input.codeSize))mark(i);
    }
    h.codeSize=hi-lo;
    h.reloc=relocations(0);
    for(i=0;i<512;i++){rank[i]=count;count+=bits(selected[i]);}
    h.syms=count*16+6;
    if(made==100)fail("too many pieces");
    filename(made);
    if(vol->find(file)||!(dest=vol->create(file,0)))fail("output unavailable");
    made++;written=0;writePart(&h,16);
    for(i=lo;i<hi;i+=n){
        n=hi-i>512?512:hi-i;
        readAt(16UL+i,n);writePart(buf,n);
    }
    relocations(1);
    for(i=0;i<names;i++){
        s=symbolAt(i);
        if(!(selected[i>>3]&(mask[i&7])))continue;
        if(s->type=='t'||s->type=='T'){
            if(s->value<lo||s->value>hi||
               (s->value==hi&&hi<input.codeSize&&s->type=='T')){
                if(s->type=='t')fail("local reference crosses piece");
                s->type='U';s->value=0;
            }else s->value-=lo;
        }
        writePart(s,16);
    }
    writePart("N65!",4);writePart(&count,2);flushPart();
    if(written!=16UL+h.codeSize+h.reloc+h.syms)fail("inconsistent output");
    outs(file);putchar(' ');dec80(h.codeSize,1);puts80(" bytes");
    lo=hi;
}
int program(int argc,char **argv){
    char *end;
    u32 value;
    if(setjmp(abortSplit)){
        while(made){filename(--made);vol->unlink(file,0);}
        return 1;
    }
    if(argc!=3&&argc!=4)fail("usage: osplit file.o prefix [bytes]");
    prefix=argv[2];end=strrchr(prefix,'/');
    if(strlen(prefix)>70||strlen(end?end+1:prefix)>10)fail("prefix too long");
    if(argc==4){
        value=strtoul(argv[3],&end,10);
        if(*end||!value||value>16384)fail("invalid limit");
        limit=value;
    }
    source=vol->find(argv[1]);
    if(!source||vol->read(source,0,&input,16)!=16)fail("input");
    symOffset=16UL+input.codeSize+input.reloc;
    if(input.magic!=OMAGIC||input.flags!=OBJ65||!input.codeSize||
       input.data||input.bss||input.syms<6||(input.syms-6)%16||
       input.reloc%6||symOffset+input.syms!=vol->size(source))
        fail("requires a text-only 0407 object");
    names=(input.syms-6)/16;
    readAt(symOffset+input.syms-6,6);
    if(memcmp(buf,"N65!",4)||*(u16*)(buf+4)!=names)fail("symbol trailer");
    while(lo<input.codeSize)piece();
    return 0;
}
