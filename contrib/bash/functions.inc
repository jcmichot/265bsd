/* Le corps d'une fonction est conservé sous forme de mots et de types.
 * Il est réduit par le même automate au moment d'un appel, ce qui évite
 * de conserver des pointeurs vers une ancienne unité de lecture. */
#define FUNSIZE 110
static char *lookup(char *name,u8 create){
    char *p=b->functions,*empty=0;
    u8 i;
    for(i=0;i<2;i++,p+=FUNSIZE){
        if(!*p)empty=p;
        else if(!strcmp(p,name))return p;
    }
    return create?empty:0;
}
static u8 define_function(u8 name,u8 start,u8 end){
    u8 i,type;
    u16 len=strlen(words[name])+2;
    char *p=lookup(words[name],1);
    if(!p||!words[name][0])return 1;
    for(i=start;i<end;i++)len+=1+(types[i]==1?strlen(words[i])+1:0);
    if(len>FUNSIZE)return 1;
    strcpy(p,words[name]);p+=strlen(p)+1;
    for(i=start;i<end;i++){
        *p++=type=types[i];
        if(type==1){strcpy(p,words[i]);p+=strlen(p)+1;}
    }
    *p=0;return 0;
}
static u8 link_functions(void){
    u8 i,n,first,root=b->root,total=nodes;
    char *p,*w;
    Tree *t;
    if(tree[root].type==21){
        t=tree+root;b->root=0;
        return define_function(t->left,t->right,t->other);
    }
    for(i=1;i<=total;i++){
        t=tree+i;
        if(t->type==21)return 1;
        if(t->type!=1||types[t->left]!=1)continue;
        p=lookup(words[t->left],0);
        if(!p)continue;
        first=b->count;p+=strlen(p)+1;
        while(*p){
            n=*p++;
            w=insert_word(b->count,n==1?strlen(p):0,0);
            if(!w)return 1;
            types[b->count-1]=n;
            if(n==1){strcpy(w,p);p+=strlen(p)+1;}
        }
        tokenize();
        if(yyparse(first))return 1;
        t->type=20;t->other=b->root;
    }
    b->root=root;
    return 0;
}
