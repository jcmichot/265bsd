/*
 * PCC native initialiser pass. Each node occupies four bytes.
 * p[1] is the last used node. The adapter supplies the length of each
 * explicit bound in the spare byte of the initializer (production 80).
 * $0a00 = block owner, $0b00 = element type, $0c00 = initializer head.
 * The reduction order lets us process arbitrarily long declaration lists
 * without recursing on the 65C02 hardware stack.
 */
int owners(p,top)
char *p;
int top;
{
    int i,k,op,l,r;
    char *block,*type;
    block=2560;
    type=2816;
    for(i=top;i>6;i--){
        k=i<<2;
        op=p[k];
        l=p[k+1];
        r=p[k+2];
        if(op==92)block[l]=i;
        if(op==15 || op==74){
            block[l]=block[i];
            block[r]=block[i];
            type[l]=type[i];
            if(op==15)type[r]=p[k+3];
            else type[r]=type[i];
        }
    }
    return 0;
}

/* Return zero on overflow. Node zero never denotes an allocated tree. */
int node(p,op,l,r)
char *p;
int op,l,r;
{
    int k;
    if(p[1]==255)return 0;
    p[1]=p[1]+1;
    k=p[1]<<2;
    p[k]=op;
    p[k+1]=l;
    p[k+2]=r;
    p[k+3]=0;
    return p[1];
}

/* Flatten a left-recursive initializer list into reversed source order. */
int flatten(p,id,list)
char *p,*list;
int id;
{
    int k,n;
    n=0;
    while(id){
        k=id<<2;
        if(n==64)return 0;
        if(p[k]!=82){
            list[n]=id;
            return n+1;
        }
        list[n]=p[k+2];
        n++;
        id=p[k+1];
    }
    return 0;
}

/* Add assignments to a local array, padding missing entries with zero. */
int emitinit(p,name,n,lim,owner)
char *p;
int name,n,lim,owner;
{
    int i,ix,target,val,set,seq;
    char *head,*list;
    head=3072;
    list=3328;
    seq=head[owner];
    for(i=0;i<lim;i++){
        ix=node(p,180,i,0);
        target=node(p,160,name,ix);
        if(i<n)val=list[n-i-1];
        else val=node(p,180,0,0);
        set=node(p,149,target,val);
        seq=node(p,12,seq,set);
        if(!seq)return 1;
    }
    head[owner]=seq;
    return 0;
}
