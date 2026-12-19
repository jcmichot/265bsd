/* The scheduler is suspended during this overlay. Check all shared
 * ranges before assigning the lease. No busy bank gets overwritten. */
#pragma code-name(push,"LEASE")
static u8 guestFree(void){
    u8 i,group,h,owner;
    u16 slot;
    u16 *keys=(u16*)0xbc00;
    u8 *x=(u8*)keys;
    for(i=35;i<64;i++)if(tasks[i].state)return 0;
    for(i=0;i<35;i++)if(!tasks[i].state)native[i]=0;
    /* X pages 8..35 map to high banks 36..63. Ignore stale owners,
     * which the extended allocator also reaps before reuse. */
    auxblock(1,0,0x80,x);
    for(i=8;i<36;i++){
        h=x[256+i];
        if(!h)continue;
        if(h>63)return 0;
        owner=x[4*h]-1;
        if(owner<64&&(native[owner]&128)&&tasks[owner].state&&
            tasks[owner].state!=ZOMBIE)return 0;
    }
    for(group=3;group<=7;group++){
        auxblock(1,bankmap[8],14+2*group,keys);
        for(slot=group==3?152:0;slot<(group==7?24:256);slot++)
            if(keys[slot] && keys[slot]!=65535u)return 0;
    }
    return 1;
}
#pragma code-name(pop)
#if GNU_AUX
extern u8 reserveGuest(void);
#endif
/* Extended file services. This overlay only borrows space already saved
 * by extraCall. File handles remain in the resident kernel. */
extern u16 fileMode;
static u8 posixCall(void){
    u8 d=COUNT,i;
    u16 node=0,mode=0;
    u32 offset;
    Handle *f=0;
    /* waitpid(WUNTRACED). Only acknowledge each stop once.
     * COUNT returns the status low byte. PID 1 requests a retry. */
    if(CALL==63){
        for(i=0;i<maxproc;i++){
            Process *child=&tasks[i];
            if(!child->state || child->parent!=pid+1 ||
               (ARG && ARG!=publicPid[i]))continue;
            node=1;
            if(child->state==STOP && child->status){
                ARG=child->status;
                child->status=0;
                COUNT=127;
                return publicPid[i];
            }
            if(child->state==ZOMBIE){
                ARG=child->status;
                COUNT=0;
                child->state=0;
                return publicPid[i];
            }
        }
        if(!node)return ERROR;
        return d&1?0:1;
    }
    if(d<NF && SELF.fd[d])f=&table[SELF.fd[d]];
    switch(ARG){
    case 0: /* stat */
        if(!validPath())return ERROR;
        node=fs->find(PATH);
        if(!node)return ERROR;
        break;
    case 1: /* fstat */
        if(!f)return ERROR;
        if(f->type<=OUTPUT)mode=0020600;
        else if(f->type<=WRITER)mode=0010600;
        else node=f->node;
        break;
    case 2: /* readdir. The offset is measured in V7 directory entries. */
        if(!validPath()||!(node=fs->find(PATH))||!(fs->mode(node)&DIR))return ERROR;
        offset=*(u32*)DATA;
        if(offset&15)return ERROR;
        while(offset<fs->size(node)){
            if(fs->read(node,offset,DATA+4,16)!=16)return ERROR;
            offset+=16;
            if(*(u16*)(DATA+4)){
                *(u32*)DATA=offset;
                DATA[20]=0;
                return 1;
            }
        }
        return 0;
    case 3: /* F_DUPFD */
        if(!f)return ERROR;
        for(i=DATA[0];i<NF;i++)if(!SELF.fd[i]){
            SELF.fd[i]=SELF.fd[d];
            if(f->type>OUTPUT)f->refs++;
            return i;
        }
        return ERROR;
    case 4: /* get access mode */
        if(!f)return ERROR;
        return f->type==INPUT||f->type==READER||f->type==FILEIN?1:2;
    case 5: /* absolute or relative seek */
        if(!f||f->type<FILEIN)return ERROR;
        offset=*(u32*)DATA;
        if(DATA[4]==1)offset+=f->pos;
        else if(DATA[4]==2)offset+=fs->size(f->node);
        else if(DATA[4])return ERROR;
        if(offset>fs->size(f->node))return ERROR;
        *(u32*)DATA=f->pos=offset;
        return 0;
    case 6: /* terminal */
        return f!=0 && f->type<=OUTPUT;
    case 7: /* tcgetpgrp */
        if(!f || f->type>OUTPUT)return ERROR;
        return ttyGroup?ttyGroup:groups[pid];
    case 8: /* tcsetpgrp must not exclude the waiting shell from scheduling. */
        if(!f || f->type>OUTPUT || !DATA[0])return ERROR;
        for(i=0;i<maxproc;i++){
            if(!tasks[i].state || tasks[i].state==ZOMBIE)continue;
            if(groups[i]==DATA[0]){
                ttyGroup=DATA[0];
                return 0;
            }
        }
        return ERROR;
    case 9: /* Create only. An existing inode never changes permissions. */
        if(!validPath())return ERROR;
        if(fs->find(PATH))return d?ERROR:0;
        fileMode=0x8000u|(*(u16 *)DATA&0777);
        node=fs->create(PATH,0);
        fileMode=0x81a4;
        return node?0:ERROR;
#if GNU_AUX
    case 10: /* Exclusive full-bank session, released on exit/exec. */
        if(bankCount!=64||maxproc!=64||pid>=35)return ERROR;
        if(!guestFree())return ERROR;
        for(i=0;i<20;i++)DATA[1+i]=bankmap[43+i];
        maxproc=35;native[pid]|=64;DATA[0]=bankmap[63];DATA[21]=bankmap[36];return 0;
    case 11:return reserveGuest();
#endif
    default:return ERROR;
    }
    memset(DATA,0,30);
    *(u16*)(DATA+2)=node;
    *(u16*)(DATA+4)=node?fs->mode(node):mode;
    *(u16*)(DATA+6)=1;
    if(node)*(u32*)(DATA+14)=fs->size(node);
    return 0;
}
