/* Cooperative X80 continuation. Only data is stored, never code, pointers,
 * CPU stacks or an open connection. Publish after a complete write. */
#define STATE REG(0x503f)
#define REQUEST REG(0x5040)
static struct {
    u32 offset, size, crc, limitRecords, output, done, record, records, left, start;
    u16 owner, cwd, outino, input;
    u8 progress, kind;
    char name[256], dest[160];
} job;
static u8 running;
static char *label(void){ return JOB==2?"cksum":"dd"; }
static int loadJob(void){
    u8 request=REQUEST;
    if(!request || (STATE&127)!=JOB)return 0;
    REQUEST=0;
    if(vol->find("/lib/xjob")!=JOB_INODE || vol->read(JOB_INODE,0,&job,sizeof job)!=sizeof job ||
       job.kind!=JOB || job.owner!=os->ids[*os->suDepth].uid ||
       job.name[255] || job.dest[159]){
        STATE=0;
        puts80("invalid X80 job");
        return 1;
    }
    if(request=='j'){
        outs(STATE&128?"RUN ":"STOP ");outs(label());putchar(' ');
        dec80(job.offset,1);puts80(" bytes");
        return 1;
    }
    if(request=='b'){
        STATE=JOB|128;
        return 1;
    }
    if((*os->cwd!=job.cwd && (job.name[0]!='/' || (job.dest[0] && job.dest[0]!='/')))){
        STATE=JOB;
        puts80("return to job directory");
        return 1;
    }
    running=request=='r';
    /* The idle hook runs after the two-character console prompt. */
    if(running && *os->cursor>=2)*os->cursor-=2;
    STATE=0;
    return 2;
}
static u8 pauseJob(char *name,char *dest){
    u8 key=REG(0xc000);
    if(running) {
        if(!(key&128))return 0;
    }else{
        if(key!=154)return 0;
        REG(0xc010)=0;
    }
    if(STATE || !name || *os->destination || *os->capture ||
       strlen(name)>=sizeof job.name || (dest && strlen(dest)>=sizeof job.dest)){
        puts80("X80 job unavailable");return 0;
    }
    if(name!=job.name)strcpy(job.name,name);
    if(!dest)job.dest[0]=0;
    else if(dest!=job.dest)strcpy(job.dest,dest);
    job.owner=os->ids[*os->suDepth].uid;
    job.cwd=*os->cwd;
    job.offset=position;job.size=limit;job.kind=JOB;job.input=source;
    if(vol->find("/lib/xjob")!=JOB_INODE || vol->write(JOB_INODE,0,&job,sizeof job)!=sizeof job){
        puts80("job save failed");return 0;
    }
    STATE=JOB|(running?128:0);
    if(!running){outs("^Z STOP ");puts80(label());}
    return 1;
}
