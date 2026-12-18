/*
 * BSD65 control-flow pass. A node is four bytes (op, left, right, extra).
 * The loader has already interned label names in names[].
 * Each child is reduced before its parent. Descending order propagates
 * the enclosing stack frame without recursion on the 65C02 page-one stack.
 */
int frames(p,top,scope)
char *p,*scope;
int top;
{
    int i,k,op,block;
    i=top;
    while(i>6){
        k=i<<2;
        op=p[k];
        block=scope[i];
        if(op==92 && p[k+1])block=i;
        switch(op){
        case 99:
            scope[p[k+1]]=block;
            break;
        case 1:case 12:case 110:
            scope[p[k+1]]=block;
        case 8:case 9:case 96:case 98:case 101:case 92:
            scope[p[k+2]]=block;
            break;
        case 97:
            scope[p[k+2]]=block;
        case 100:
            scope[p[k+3]]=block;
        }
        i--;
    }
    return 0;
}

/* Return 1 on a duplicate, 2 for an unknown name, 3 on a stack mismatch.
 * Resolve forward and backward references after collecting definitions.
 */
int main(p)
char *p;
{
    char *scope,*names,*defs;
    int i,k,top,target;
    scope=2560;
    names=2816;
    defs=3072;
    top=p[1];
    frames(p,top,scope);
    for(i=7;i<=top;i++){
        k=i<<2;
        if(p[k]!=111)continue;
        if(defs[names[i]])return 1;
        defs[names[i]]=i;
    }
    i=7;
next:
    if(i>top)return 0;
    k=i<<2;
    if(p[k]==106){
        target=defs[names[i]];
        if(!target)return 2;
        if(scope[i]!=scope[target])return 3;
        p[k+1]=target;
    }
    i++;
    goto next;
}
