#include "fastalloc.h"
#include "replace.h"
#include "verify.h"
static u8 *sector;
static u16 staging;
static u32 written,expected;
#include "progress.h"
static char *target,*remote;
/* Hash each sector before it leaves the receive buffer. */
static u8 saveSector(u16 n)
{
    feedHash(sector,n);
    if(vol->write(staging,written,sector,n)!=n) return 0;
    written+=n;
    return 1;
}
/* Request index 0 with ITEM_TRANSFER | ITEM_IS_NEW and four zero
 * checksum header fields. Only positive literal tokens are legal. */
static u8 receiveFile(void)
{
    static const u8 request[22]={0,0,0,0,0,160};
    u16 fill=0,i;
    u32 left=expected,token;
    if(!siblingPaths(target,".rs65") || vol->find(newPath) || vol->find(oldPath)) return 0;
    i=vol->find(target);
    if(i && (vol->mode(i)&0170000u)!=REGULAR) return 0;
    staging=vol->create(newPath,0);
    if(!staging) return 0;
    beginHash();
    written=0;
    if(verbose){puts80(remote);startedAt=secondsNow();}
    if(!sendbuf((const char*)request,22)) return 0;
    for(i=0;i<22;i++) if(nextbyte()!=request[i]) return 0;
    for(;;){
        token=rs_number();
        if(rs_failed || token>left || token>32768UL) return 0;
        if(!token) break;
        left-=token;
        /* Keep protocol headers buffered, stream literals into V7 sectors. */
        while(token){
            u16 chunk=512-fill;
            if(chunk>token) chunk=(u16)token;
            if(!remaining || rs_pos<used){
                sector[fill++]=nextbyte();
                token--;
            }else{
                if(chunk>remaining) chunk=(u16)remaining;
                chunk=readRing(sector+fill,chunk);
                remaining-=chunk;
                token-=chunk;
                fill+=chunk;
            }
            if(rs_failed) return 0;
            if(fill==512){
                if(!saveSector(fill)) return 0;
                if(verbose>1 && !((u16)(written)&16383)) reportRate(written);
                fill=0;
            }
        }
    }
    if(left || (fill && !saveSector(fill)) || written!=expected) return 0;
    for(i=0;i<16;i++) digest[i]=nextbyte();
    return !rs_failed;
}
static u8 commitFile(void)
{
    if(verbose){outs("RX ");reportRate(expected);if(checkDisk) puts80("Checking V7");}
    if(!endHash(expected) || vol->size(staging)!=expected || (checkDisk && !verifyV7(staging,expected,sector))){
        puts80("rsync: V7 checksum failed");
        return 0;
    }
    if(vol->find(target)){
        if(!publish(newPath,target,oldPath)) return 0;
    }else if(!os->link(newPath,target) || !vol->unlink(newPath,0)) return 0;
    staging=0;
    if(verbose){outs("Total ");reportRate(expected);}
    dec80(expected,1);
    puts80(" bytes V7 MD4 OK");
    return 1;
}
