/* Rebuild a native block while keeping both sides of the edited interval.
 * JOB->dir carries the byte offset during TXT_ADD only. No holes on disk
 * are needed: skipped bytes are materialized as zeroes. */
static u8 textBlock(u16 pos,u8 *dst,u16 n,u8 dos){
    u16 i,take=0,at;
    u16 size;
    if(!n)return 1;
    size=(u16)vol->size(JOB->old);
    if(JOB->aux>80||pos>JOB->length||n>JOB->length-pos)return 0;
    if(pos<size){
        take=size-pos;
        if(take>n)take=n;
        if(vol->read(JOB->old,pos,dst,take)!=take)return 0;
    }
    for(i=0;i<n;i++){
        at=pos+i-JOB->dir;
        if(at<JOB->aux)dst[i]=JOB->tail[at];
        else if(i>=take)dst[i]=0;
        if(dst[i]==10)dst[i]=13;
        if(dos&&dst[i])dst[i]|=128;
    }
    return 1;
}
