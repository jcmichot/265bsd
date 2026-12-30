/* X80, rsync 2.6.9 wire subset. Anonymous listing and single-file pull.
 * No file list allocation: retain only the last pathname, mode and mtime.
 * W5100 indirect registers follow x80/console.c, socket 0, 2 KiB rings.
 */
#include "lib.h"
#include <string.h>
#define S 0x400
#define R(a) mon->regread(a)
static const Monitor *mon;
volatile u8 *rs_io;
u8 *dest;
void __fastcall__ burst(u8 count);
static u8 buffer[256], rs_failed, framed;
static u16 rs_pos, used;
static u32 remaining;
static char rs_name[256];

static void wr(u16 a,u8 value)
{
    /* Indexed stores on a 65C02 perform a dummy read. */
    rs_io[4]=1;
    rs_io[5]=a>>8;
    rs_io[6]=a;
    rs_io[7]=value;
    rs_io[4]=3;
}
static u16 word(u16 a)
{
    u16 hi=R(a);
    return (hi<<8)|R(a+1);
}
static void setword(u16 a,u16 value)
{
    wr(a,value>>8);
    wr(a+1,value);
}
static u8 command(u8 op)
{
    u16 tries=12000;
    wr(S+1,op);
    while(--tries) if(!R(S+1)) return 1;
    return 0;
}
static u16 serialPort;
static u8 connect4(u8 *ip,u16 port)
{
    u16 tries=30000;
    u8 i;
    if(!command(16)) return 0;
    wr(S,1);
    wr(S+2,255);
    setword(S+4,49152u+(serialPort++&16383));
    if(!command(1)||R(S+3)!=19) return 0;
    for(i=0;i<4;i++) wr(S+12+i,ip[i]);
    setword(S+16,port);
    if(command(4)) while(--tries) {
        i=R(S+3);
        if(i==23) return 1;
        if(!i) break;
    }
    return 0;
}
static u8 sendbuf(const char *p,u16 n)
{
    u16 ptr,t=30000;
    if(rs_failed) return 0;
    while(--t && word(S+32)<n) {}
    if(!t) return 0;
    ptr=word(S+36);
    while(n--) wr(0x4000+(ptr++ & 2047),*p++);
    setword(S+36,ptr);
    wr(S+2,0x18);
    if(!command(32)) return 0;
    while(--t) {
        u8 flags=R(S+2);
        if(flags&8) break;
        if(flags&16) return 1;
    }
    return 0;
}
static u8 sendstr(const char *s) { return sendbuf(s,strlen(s)); }

/* Read a stable size before acknowledging bytes to the controller. */
static u16 readRing(u8 *out,u16 limit)
{
    u16 t=30000,n,ptr,avail,part;
    while(--t){
        n=word(S+38);
        if(n && n==word(S+38)) break;
        if(!n && R(S+3)!=23 && !word(S+38)) break;
    }
    if(!t || !n || n>2048){rs_failed=1;return 0;}
    if(n>limit) n=limit;
    ptr=word(S+40);
    dest=out;
    for(avail=n;avail;avail-=part){
        part=2048-(ptr&2047);
        if(part>256) part=256;
        if(part>avail) part=avail;
        rs_io[5]=0x60+((ptr>>8)&7);
        rs_io[6]=ptr;
        burst((u8)part);
        dest+=part;
        ptr+=part;
    }
    setword(S+40,ptr);
    if(!command(64)) rs_failed=1;
    return n;
}
static u8 rawbyte(void)
{
    if(rs_failed) return 0;
    if(rs_pos==used){
        used=readRing(buffer,256);
        rs_pos=0;
        if(rs_failed) return 0;
    }
    return buffer[rs_pos++];
}
static u8 rs_line(void)
{
    u16 i=0;
    while(i<255 && !rs_failed) {
        u8 c=rawbyte();
        if(c==10) { rs_name[i]=0; return 1; }
        if(c<32 || c>=127) c=63;
        rs_name[i]=c;
        i++;
    }
    return 0;
}
/* Only DATA (tag 7) is accepted. Never parse diagnostics as filenames. */
static u8 nextbyte(void)
{
    u8 high,tag;
    if(rs_failed) return 0;
    if(framed) {
        if(!remaining) {
            remaining=rawbyte();
            remaining|=(u16)rawbyte()<<8;
            high=rawbyte();
            tag=rawbyte();
            remaining|=(u32)high<<16;
            if(tag!=7 || !remaining) { rs_failed=1; return 0; }
        }
        remaining--;
    }
    return rawbyte();
}
static u32 rs_number(void)
{
    u8 i;
    u32 value=0;
    for(i=0;i<32;i+=8) value|=(u32)nextbyte()<<i;
    return value;
}
/* 2.6.9 flist.c, protocol 29. No -o, -g, -H, -D, -l or -c.
 * The high word of a longint must fit our unsigned 32-bit display. */
#include "receive.h"
#include "tree.h"
static u8 listing(void)
{
    u8 flags,prefix;
    u16 i,previous=0;
    u32 n,size,mode=0,mtime=0,count=0;
    while((flags=nextbyte())!=0) {
        if((flags&4) && nextbyte()) return 0;
        prefix=(flags&32)?nextbyte():0;
        n=(flags&64)?rs_number():nextbyte();
        if(prefix>previous || n>255u-prefix || !n || rs_failed) return 0;
        previous=prefix+(u16)n;
        for(i=prefix;i<previous;i++) {
            u8 c=nextbyte();
            if(c<32 || c>=127) c=63;
            rs_name[i]=c;
        }
        rs_name[i]=0;
        size=rs_number();
        if(size==0xffffffffUL) {
            size=rs_number();
            if(rs_number()) return 0;
        }
        if(!(flags&128)) mtime=rs_number();
        if(!(flags&2)) mode=rs_number();
        if(rs_failed) return 0;
        if(target){
            if(count || (mode&0170000UL)!=REGULAR) return 0;
            if(base && (size!=item.length || mtime!=item.stamp)) return 0;
            expected=size;
        }else if(base){
            if(!remember(size,mtime,(u16)mode)) return 0;
        }
        putchar((mode&0170000UL)==0040000UL?'d':'-');
        dec80(size,11);
        dec80(mtime,12);
        putchar(' ');
        puts80(rs_name);
        count++;
    }
    if(rs_failed || rs_number()!=0) return 0;
    if(target && (count!=1 || !receiveFile())) return 0;
    /* Three end-of-phase indices, then the five server statistics. */
    for(i=0;i<3;i++) {
        if(!sendbuf("\377\377\377\377",4) || rs_number()!=0xffffffffUL) return 0;
    }
    for(i=0;i<5;i++) {
        if(rs_number()==0xffffffffUL) { rs_number(); rs_number(); }
    }
    if(rs_failed || !sendbuf("\377\377\377\377",4)) return 0;
    if(target) return commitFile();
    dec80(count,1);
    puts80(" entries OK");
    return 1;
}
static u8 session(char *module)
{
    u8 i;
    if(!sendstr("@RSYNCD: 29.0\n") || !rs_line()) return 0;
    if(strncmp(rs_name,"@RSYNCD: ",9) || atoi(rs_name+9)<29) return 0;
    puts80(rs_name);
    if(!sendstr(module) || !sendstr("\n")) return 0;
    for(i=0;i<32;i++) {
        if(!rs_line()) return 0;
        if(!strcmp(rs_name,"@RSYNCD: OK")) break;
        puts80(rs_name);
        if(rs_name[0]=='@') return 0;
    }
    if(i==32 || !sendstr("--server\n--sender\n")) return 0;
    if(!sendstr(target?"-W\n.\n":"-r\n--list-only\n.\n")) return 0;
    if(!sendstr(module) || !sendstr("/") || (target && !sendstr(remote))
       || !sendstr("\n\n")) return 0;
    seed=rs_number();
    if(rs_failed || !sendbuf("\0\0\0\0",4)) return 0;
    framed=1;
    puts80("Protocol 29   size / mtime (Unix) / path");
    return listing();
}
int program(int argc,char **argv)
{
    u8 ip[4],i,ok;
    u16 port=873;
    u32 value;
    char *p,*end,*module;
    checkDisk=0;
    verbose=0;
    while(argc>1){
        if(!strcmp(argv[1],"--verify-disk")) checkDisk=1;
        else if(!strcmp(argv[1],"-v")) verbose=1;
        else if(!strcmp(argv[1],"-vv") || !strcmp(argv[1],"--progress")) verbose=2;
        else break;
        argv++; argc--;
    }
    base=0; manifest=0; total=0;
    serialPort=REG(0x4e)*37u;
    target=0;
    staging=0;
    if(argc==4 && !strcmp(argv[1],"-rtp")){
        base=argv[3];
        if(!*base || strlen(base)>60 || strstr(base,".rs65-")) goto usage;
        end=base+strlen(base)-1;
        if(*end=='/') *end=0;
        if(!*base) goto usage;
        fastinit();
        sector=fastalloc(512);
        if(!sector) return 1;
    }else if(argc==4 && !strcmp(argv[1],"--whole-file")){
        target=argv[3];
        end=strrchr(target,'/');
        end=end?end+1:target;
        if(!*end || strlen(end)>14 || !strcmp(end,".") || !strcmp(end,"..")) goto usage;
        fastinit();
        sector=fastalloc(512);
        if(!sector) return 1;
    }else if(argc!=3 || strcmp(argv[1],"--list-only")) goto usage;
    p=argv[2];
    for(i=0;i<4;i++) {
        value=strtoul(p,&end,10);
        if(end==p || value>255 || *end!=(i==3?':':'.')) goto usage;
        ip[i]=value;
        p=end+1;
    }
    if(*p!=':') {
        value=strtoul(p,&end,10);
        if(!value || value>65535UL || *end!=':') goto usage;
        port=value;
        p=end;
    }
    module=++p;
    while(*p && *p!='/') {
        if(!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-",*p)) goto usage;
        p++;
    }
    if(p==module || *module=='-') goto usage;
    if(target){
        if(!*p || !p[1]) goto usage;
        remote=p+1;
        if(strstr(remote,"..") || *remote=='/') goto usage;
        for(end=remote;*end;end++)
            if(!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./-",*end)) goto usage;
    }else if(*p && p[1]) goto usage;
    *p=0;
    mon=os->monitor;
    if(!*mon->slot) goto offline;
    rs_io=(volatile u8*)(0xc080+16u*(*mon->slot));
    rs_io[4]=3;
    if((rs_io[4]&3)!=3 || R(26)!=85 || R(27)!=85) goto offline;
    if(base){
        if(vol->find(scratch)) return 1;
        manifest=vol->create(scratch,0);
        ok=manifest && tree(ip,port,module);
        if(manifest) vol->unlink(scratch,0);
    }else ok=exchange(ip,port,module);
    if(staging) vol->unlink(newPath,0);
    if(target) fastrelease(FASTBASE);
    if(!ok) puts80("rsync: session failed");
    return !ok;
offline:
    puts80("rsync: configure W5100");
    return 1;
usage:
    puts80("rsync --whole-file IPv4::module/file destination");
    puts80("rsync --list-only IPv4[:port]:module/ (use :: for 873)");
    return 2;
}
