/* Resolve a directory destination before creating the output exclusively.
 * Never truncate a pre-existing file, even if it aliases the source. */
static char target[48];
static void copyError(const char *file,const char *reason){
    emitError("cp: ");
    emitError(file);
    error(reason);
}
int entry(void){
    char *dst=split(args), *leaf;
    u8 in,out,n,w,dir;
    if(!*args || !*dst)error("usage: cp source destination");
    if(strlen(dst)>=sizeof target)error("cp: destination path too long");
    in=openfile(args,0);
    strcpy(target,dst);
    strcpy(PATH,target);
    FD=3;
    dir=openfd();
    if(dir!=255){
        FD=dir;closefd();
        leaf=strrchr(args,'/');
        leaf=leaf?leaf+1:args;
        if(strlen(leaf)>14)error("cp: V7 name too long, specify a shorter destination");
        if(strlen(target)+strlen(leaf)+2>sizeof target)error("cp: destination path too long");
        if(target[strlen(target)-1]!='/')strcat(target,"/");
        strcat(target,leaf);
    }
    strcpy(PATH,target);
    FD=2;
    out=openfd();
    if(out==255)copyError(target,": cannot create (exists or not writable)");
    for(;;){
        FD=in;COUNT=128;n=getfd();
        if(!n)return 0;
        if(n>128)break;
        FD=out;COUNT=n;w=putfd();
        if(w!=n)break;
    }
    FD=out;closefd();
    strcpy(PATH,target);FD=0;pathop();
    if(n>128)copyError(args,": read error");
    else copyError(target,": write error");
    return 1;
}
