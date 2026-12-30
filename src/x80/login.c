/* V7 console accounts. Commit the new frame only after authentication. */
#include "lib.h"
#include "console_auth.h"
#ifdef CMD_su
#include "identity_vars.h"
#endif

static Identity target;
static u8 prefix;
static u32 record_at;

/* Decimal V7 IDs, 0 through 32767. Require a terminating colon. */
static char *read_id(char *s,u16 *id)
{
    u32 value=0;
    if(*s<'0'||*s>'9')return 0;
    while(*s>='0'&&*s<='9'){
        value=value*10+(*s++-'0');
        if(value>32767)return 0;
    }
    *id=value;
    return *s==':'?s+1:0;
}
static char record[256],secret[64];
static u8 block[128];

/* Read a whole account record. Reject truncated files and duplicate names. */
static u8 account_record(void)
{
    u16 ino=vol->find("/etc/passwd"),i,n;
    u32 pos=0,size;
    u8 used=0,found=0;
    static char line[256];
    if(!ino)return 0;
    size=vol->size(ino);
    while(pos<size){
        n=size-pos>sizeof(block)?sizeof(block):(u16)(size-pos);
        if(vol->read(ino,pos,block,n)!=n)return 0;
        pos+=n;
        for(i=0;i<n;i++){
            if(!block[i])return 0;
            if(block[i]!=10){
                if(used==255)return 0;
                line[used++]=block[i];
            }else{
                line[used]=0;
                if(used>=prefix && line[prefix-1]==':' && !strncmp(line,target.name,prefix-1)){
                    if(found)return 0;
                    record_at=pos-n+i-used;
                    strcpy(record,line);
                    found=1;
                }
                used=0;
            }
        }
    }
    return found && !used;
}

#ifndef CMD_passwd
/* Load a bounded membership vector once, before publishing a frame.
 * Never grant a partial set on a short read or membership overflow. */
static u8 memberships(void)
{
    u16 ino=vol->find("/etc/group"),n,i,gid;
    u32 pos=0,size;
    u8 used=0,count=0,j;
    char *p,*end;
    if(!ino)return 0;
    memset(target.extra,255,sizeof(target.extra));
    size=vol->size(ino);
    while(pos<size){
        n=size-pos>128?128:(u16)(size-pos);
        if(vol->read(ino,pos,block,n)!=n)return 0;
        pos+=n;
        for(i=0;i<n;i++){
            if(!block[i])return 0;
            if(block[i]!=10){
                if(used==255)return 0;
                record[used++]=block[i];
                continue;
            }
            record[used]=0;used=0;
            if(!*record || *record=='#')continue;
            p=strchr(record,':');
            if(!p || !(p=strchr(p+1,':')) || !(p=read_id(p+1,&gid)))return 0;
            while(*p){
                end=strchr(p,',');
                if(end)*end=0;
                if(gid!=target.gid && !strcmp(p,target.name)){
                    for(j=0;j<count && target.extra[j]!=gid;j++);
                    if(j==count){
                        if(count==4)return 0;
                        target.extra[count++]=gid;
                    }
                    break;
                }
                if(!end)break;
                p=end+1;
            }
        }
    }
    return !used;
}
#endif

/* Constants from the distribution SHA-256 implementation. */
#define WORDS 8
static const u32 initial[]={0x6a09e667UL,0xbb67ae85UL,0x3c6ef372UL,0xa54ff53aUL,
    0x510e527fUL,0x9b05688cUL,0x1f83d9abUL,0x5be0cd19UL};
const u32 sha_k[]={
0x428a2f98UL, 0x71374491UL, 0xb5c0fbcfUL, 0xe9b5dba5UL,
0x3956c25bUL, 0x59f111f1UL, 0x923f82a4UL, 0xab1c5ed5UL,
0xd807aa98UL, 0x12835b01UL, 0x243185beUL, 0x550c7dc3UL,
0x72be5d74UL, 0x80deb1feUL, 0x9bdc06a7UL, 0xc19bf174UL,
0xe49b69c1UL, 0xefbe4786UL, 0x0fc19dc6UL, 0x240ca1ccUL,
0x2de92c6fUL, 0x4a7484aaUL, 0x5cb0a9dcUL, 0x76f988daUL,
0x983e5152UL, 0xa831c66dUL, 0xb00327c8UL, 0xbf597fc7UL,
0xc6e00bf3UL, 0xd5a79147UL, 0x06ca6351UL, 0x14292967UL,
0x27b70a85UL, 0x2e1b2138UL, 0x4d2c6dfcUL, 0x53380d13UL,
0x650a7354UL, 0x766a0abbUL, 0x81c2c92eUL, 0x92722c85UL,
0xa2bfe8a1UL, 0xa81a664bUL, 0xc24b8b70UL, 0xc76c51a3UL,
0xd192e819UL, 0xd6990624UL, 0xf40e3585UL, 0x106aa070UL,
0x19a4c116UL, 0x1e376c08UL, 0x2748774cUL, 0x34b0bcb5UL,
0x391c0cb3UL, 0x4ed8aa4aUL, 0x5b9cca4fUL, 0x682e6ff3UL,
0x748f82eeUL, 0x78a5636fUL, 0x84c87814UL, 0x8cc70208UL,
0x90befffaUL, 0xa4506cebUL, 0xbef9a3f7UL, 0xc67178f2UL,
};
extern u8 sha_block[64],sha_state[32];
extern void sha_compress(void),sha_clear(void);
static u8 inner[32],outer[32],digest[32],result[32];
static const char hex[]="0123456789abcdef";
#define PREFIX "$pbkdf2-sha256$16$"
#define PREFIX_LEN (sizeof(PREFIX)-1)
#define HASH_LEN (PREFIX_LEN+32+1+64)
static u8 rounds; /* Decimal two-digit work factor, 08 through 64. */

/* HMAC precomputation. Passwords are at most 63 bytes. */
static void pad(u8 value,u8 *saved)
{
    u8 i;
    memset(sha_block,value,64);
    for(i=0;secret[i];i++)sha_block[i]^=secret[i];
    memcpy(sha_state,initial,32);
    sha_compress();
    memcpy(saved,sha_state,32);
}

/* Complete a SHA-256 message with a 64-byte prefix and a short suffix. */
static void finish(u8 *saved,u8 length)
{
    u8 i;
    if(saved!=sha_state)memcpy(sha_state,saved,32);
    sha_block[length]=128;
    memset(sha_block+length+1,0,63-length);
    sha_block[62]=2+(length>>5);
    sha_block[63]=length<<3;
    sha_compress();
    for(i=0;i<32;i++)digest[i]=sha_state[i^3];
}

static void encode(char *dst,u8 *src,u8 count)
{
    while(count--){
        *dst++=hex[*src>>4];
        *dst++=hex[*src++&15];
    }
}

/* PBKDF2-HMAC-SHA256, one 32-byte output block. The salt is ASCII.
 * The on-disk encoding is local to this port, not crypt(3). */
static void derive(char *salt,char *out)
{
    u8 i,j;
    pad(0x36,inner);
    pad(0x5c,outer);
    memset(result,0,32);
    for(i=0;i<rounds;i++){
        if(!i){
            memcpy(sha_block,salt,32);
            memset(sha_block+32,0,3);
            sha_block[35]=1;
            finish(inner,36);
        }else{
            memcpy(sha_block,digest,32);
            finish(inner,32);
        }
        memcpy(sha_block,digest,32);
        finish(outer,32);
        for(j=0;j<32;j++)result[j]^=digest[j];
    }
    encode(out,result,32);
    memset(inner,0,32);
    memset(outer,0,32);
    memset(digest,0,32);
    memset(result,0,32);
    sha_clear();
}

static char hash[HASH_LEN+1],computed[64];
#ifdef CMD_passwd
static char confirm[64];
#endif
static u8 verify(void)
{
    char *tail;
    u8 i,bad=0;

    tail=strchr(record+prefix,':');
    if(!tail || tail-record!=HASH_LEN+prefix)return 0;
    tail=read_id(tail+1,&target.uid);
    if(!tail || !(tail=read_id(tail,&target.gid)))return 0;
    tail=strchr(tail,':');
    if(!tail || tail[1]!='/')return 0;
    ++tail;
    for(i=0;tail[i] && tail[i]!=':';i++){
        if(i>=sizeof(target.home)-1)return 0;
        target.home[i]=tail[i];
    }
    target.home[i]=0;
    if(strcmp(tail+i,":/bin/sh"))return 0;
    memcpy(hash,record+prefix,HASH_LEN);
    if(strncmp(hash,PREFIX,PREFIX_LEN-3) || hash[PREFIX_LEN-1]!='$' ||
       hash[PREFIX_LEN+32]!='$')return 0;
    for(i=PREFIX_LEN-3;i<PREFIX_LEN-1;i++)
        if(hash[i]<'0' || hash[i]>'9')return 0;
    rounds=10*(hash[PREFIX_LEN-3]-'0')+hash[PREFIX_LEN-2]-'0';
    if(rounds<8 || rounds>64)return 0;
    for(i=0;i<32;i++)if(!strchr(hex,hash[PREFIX_LEN+i]))return 0;
    derive(hash+PREFIX_LEN,computed);
    for(i=0;i<64;i++)bad|=computed[i]^hash[PREFIX_LEN+33+i];
    memset(computed,0,sizeof(computed));
    return !bad;
}

#ifdef CMD_passwd
/* As in V7 passwd, stage a complete new file in /etc/ptmp. Preserve the
 * original inode and its permissions. Do not remove the temporary file
 * after an uncertain metadata commit. This V7 volume has no journal. */
static u8 change(void)
{
    u16 ino=vol->find("/etc/passwd"),tmp,n,i;
    u32 pos=0,size,at;
    static u8 before[64],after[64],old[44],check[128];
    char *path="/etc/ptmp";
    if(!ino || ino>8192 || *os->locked || vol->find(path))return 0;
    size=vol->size(ino);
    if(!os->getinode(ino,before,0) || !(before[0]&0200))return 0;
    tmp=vol->create(path,0);
    if(!tmp || tmp>8192)return 0;
    while(pos<size){
        n=size-pos>128?128:(u16)(size-pos);
        if(vol->read(ino,pos,block,n)!=n)goto abort_write;
        for(i=0;i<n;i++){
            at=pos+i;
            if(at>=record_at+prefix && at<record_at+prefix+HASH_LEN)
                block[i]=hash[(u16)(at-record_at-prefix)];
        }
        if(vol->write(tmp,pos,block,n)!=n ||
           vol->read(tmp,pos,check,n)!=n || memcmp(block,check,n))goto abort_write;
        pos+=n;
    }
    if(!os->getinode(tmp,after,0) || vol->size(tmp)!=size)goto abort_write;
    memcpy(old,before+8,44);
    memcpy(before+8,after+8,44);
    memcpy(after+8,old,44);
    if(!os->getinode(ino,before,1) || !os->getinode(tmp,after,1)){
        puts80("Check /etc/ptmp and run fsck");return 0;
    }
    if(!vol->unlink(path,0))puts80("Check /etc/ptmp");
    return 1;
abort_write:
    vol->unlink(path,0);
    return 0;
}

static u8 update(void)
{
    u32 tick;
    outs("New password: ");
    if(!read_field(secret,sizeof(secret),0))return 1;
    outs("Retype new password: ");
    if(!read_field(confirm,sizeof(confirm),0) || strcmp(secret,confirm)){
        puts80("Passwords differ");return 1;
    }
    /* Evolve the seed even without a clock. This is a public salt.
     * Separate installations should start with distinct host seeds. */
    memcpy(sha_state,initial,32);
    memcpy(sha_block,hash+PREFIX_LEN,32);
    tick=*os->monitor->irqTotal;
    memcpy(sha_block+32,&tick,4);
    finish(sha_state,36);
    encode(hash+PREFIX_LEN,digest,16);
    derive(hash+PREFIX_LEN,hash+PREFIX_LEN+33);
    /* Narrow the trusted overlay privilege to the staged replacement.
     * The old password and both copies of the new one were checked above. */
    {
        Identity *me=os->ids+*os->suDepth;
        u16 saved=me->uid;
        u8 ok;
        if(saved && saved!=target.uid)return 1;
        if(!(vol->mode(vol->find("/bin/passwd"))&04000))return 1;
        me->uid=0;
        ok=change();
        me->uid=saved;
        if(!ok){puts80("Password update failed");return 1;}
    }
    puts80("Password changed");
    return 0;
}
#endif

int program(int argc,char **argv)
{
    u8 ok,rc=1;
    char *name=argc==2?argv[1]:"root";
#ifdef CMD_login
    u16 ino,n,i;
    u32 at=0;
#endif
    if(*os->capture || *os->destination || *os->input)return 1;
#ifdef CMD_login
    if(argc!=2)return 1;
#else
    if(argc>2)return 1;
#ifdef CMD_passwd
    if(argc==1)name=os->ids[*os->suDepth].name;
    if(os->ids[*os->suDepth].uid && strcmp(name,os->ids[*os->suDepth].name)){
        puts80("passwd: permission denied");return 1;
    }
#endif
#endif
    /* Read the account before the prompt. Always ask for the password,
     * including on a failed lookup, and fail closed on any read error. */
    if(!*name || strlen(name)>=sizeof(target.name)||strchr(name,':'))return 1;
    strcpy(target.name,name);
    prefix=strlen(name)+1;
    ok=account_record();
    outs("Password: ");
    ok=read_field(secret,sizeof(secret),0) && ok && verify();
    memset(secret,0,sizeof(secret));
    if(!ok){
        puts80("Login incorrect");return 1;
    }
#ifdef CMD_passwd
    rc=update();
    memset(confirm,0,sizeof(confirm));
    memset(secret,0,sizeof(secret));
#else
    if(!memberships()){puts80("Invalid group database");return 1;}
#ifdef CMD_su
    if(os->busy()){puts80("Jobs active");return 1;}

    if(*os->suDepth>=8){puts80("su nesting limit");return 1;}
    ++*os->suDepth;
    os->ids[*os->suDepth]=target;
    identityVars(os->bindings,os->attributes,&target);
    outs("su: ");puts80(target.name);
#else
    if(os->arguments!=os->consoleLine)return 1;
    os->ids[0]=target;
    *os->cwd=2;
    strcpy(os->cwdName,"/");
    ino=vol->find("/etc/motd");
    if(ino)while(at<vol->size(ino)){
        n=vol->read(ino,at,block,sizeof(block));
        if(!n || n>sizeof(block))break;
        at+=n;
        for(i=0;i<n;i++)putchar(block[i]);
    }
    if(os->arguments==os->consoleLine)os->arguments[0]=1;
#endif
    rc=0;
#endif
    return rc;
}
