/* K&R front end to the native initializer routines in init.c. */
int assign(p,id,n,lim)
char *p;
int id,n,lim;
{
    int k,d;
    char *block,*type;
    block=2560;
    type=2816;
    k=id<<2;
    d=p[k+1]<<2;
    if(!block[id]){
        p[k+3]=n;
        return 0;
    }
    if(type[id]!=1 && type[id]!=2)return 5;
    if(emitinit(p,p[d+1],n,lim,block[id]))return 1;
    p[k]=59;
    p[k+1]=p[d+1];
    p[k+2]=p[d+2];
    p[k+3]=0;
    return 0;
}
int one(p,id)
char *p;
int id;
{
    int k,d,n,lim,ix;
    char *list;
    list=3328;
    k=id<<2;
    d=p[k+1]<<2;
    n=flatten(p,p[k+2],list);
    if(!n)return 2;
    lim=p[k+3];
    if(p[d]==56 && p[d+3]){
        ix=node(p,180,n,0);
        if(!ix)return 1;
        p[d]=59;
        p[d+2]=ix;
        lim=n;
    }
    if(p[d]!=59 || !lim)return 3;
    if(n>lim)return 4;
    return assign(p,id,n,lim);
}
int runinit(p)
char *p;
{
    int top,i,k,status,seq;
    char *head;
    int first[2]={7,0};
    head=3072;
    for(i=0;i<256;i++)head[i]=0;
    top=p[1];
    owners(p,top);
    for(i=first[0];i<=top;i++){
        k=i<<2;
        if(p[k]==80){
            status=one(p,i);
            if(status)return status;
        }
    }
    for(i=first[0];i<=top;i++){
        k=i<<2;
        if(p[k]==92 && head[i]){
            seq=node(p,12,head[i],p[k+2]);
            if(!seq)return 1;
            p[k+2]=seq;
        }
    }
    return first[1];
}

/* The kernel reloads the next overlay after RTS. The continuation
 * in $75c0 survives both loads. Xapi.command lives at byte 12. */
int main(api)
int *api;
{
    int *ctrl;
    char *signal,*tree;
    ctrl=30144;
    if(ctrl[0]!=16501)return 1;
    tree=28928;
    ctrl[1]=runinit(tree);
    api[6]=30160;
    signal=ctrl[2];
    *signal=7;
    return 0;
}
