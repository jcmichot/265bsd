/* Materialize scalar storage from the semantic IR without increasing
 * the working set of f77gen. A first pass validates common slot types
 * and emits global declarations. A second pass maps local PCC names
 * to those global cells, one program unit at a time.
 */
#include "passio.h"
#include "semir.h"
#ifdef F77_X80
#include "fartable.h"
#endif
#define MAXKEY 9999
#ifdef F77_X80
static FarTable types;
static unsigned char typemap[20];
static unsigned char *type_at(unsigned int i){return (unsigned char*)table_at(&types,i);}
static unsigned char *type_write(unsigned int i){return (unsigned char*)table_write(&types,i);}
#else
static unsigned char type_records[MAXKEY+1];
#define type_at(i) (&type_records[i])
#define type_write(i) (&type_records[i])
#endif
static PassInput ir,source;
static PassOutput result;
static unsigned int mapping[IR_SYMBOLS];
static char c_line[1024];
static int have_storage;
#ifdef F77_X80
static const char *source_path;
#endif
static int txt(const char *s){return out_bytes(&result,s,strlen(s));}
static int read_ir(unsigned long *v)
{
    int op,c,i;
    op=in_byte(&ir);if(op<0)return -1;
    *v=0;
    for(i=0;i<4;i++){
        c=in_byte(&ir);if(c<0)return -1;
        *v|=(unsigned long)c<<(8*i);
    }
    if(op==IR_FP_CONST)for(i=0;i<(unsigned char)*v;i++)if(in_byte(&ir)<0)return -1;
    return op;
}
static int magic(void)
{
    unsigned char i;
    for(i=0;i<4;i++)if(in_byte(&ir)!="F7S5"[i])return 0;
    return 1;
}
static int emit_key(unsigned int n)
{
    char s[6],*p=s+5;*p=0;
    do{*--p='0'+n%10;n/=10;}while(n);
    return txt(p);
}
static const char *ctype(unsigned char type)
{
    switch(type){
    case 2:case 3:return "short ";case 4:return "long ";
    case 5:return "float ";case 8:return "double ";
    }
    return 0;
}
static int globals(void)
{
    int op;
    unsigned long v;
    unsigned int key;
    unsigned char type,old;
    if(!magic())return 0;
    while((op=read_ir(&v))>=0){
        if(op==IR_DECL&&(v&IR_STATIC)){
            key=IR_STATIC_KEY(v);type=(v>>IR_TYPE_SHIFT)&15;
            if(!key||key>MAXKEY||!ctype(type)||(v&(3UL<<IR_FORMAL_SHIFT)))return 0;
            old=*type_at(key);
            if(old&&old!=type)return 0;
            if(!old){
                *type_write(key)=type;
                if(!txt(ctype(type))||!txt("g")||!emit_key(key)||!txt(";\n"))return 0;
            }
            have_storage=1;
        }
        if(op==IR_EOF)return in_byte(&ir)==-1;
    }
    return 0;
}
static int next_unit(void)
{
    int op;
    unsigned long v;
    unsigned int id;
    memset(mapping,0,sizeof(mapping));
    op=read_ir(&v);
    if(op!=IR_BEGIN&&op!=IR_ROUTINE)return 0;
    while((op=read_ir(&v))>=0){
        if(op==IR_DECL&&(v&IR_STATIC)){
            id=(unsigned int)(v&IR_ID_MASK);
            mapping[id]=IR_STATIC_KEY(v);
        }else if(op==IR_END)return 1;
        else if(op==IR_EOF)return 0;
    }
    return 0;
}
static int ident(char c)
{
    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';
}
static unsigned int local_id(const char *p,const char **end)
{
    unsigned int n=0;
    if(*p++!='v'||*p<'0'||*p>'9')return 65535u;
    while(*p>='0'&&*p<='9'){
        if(n>=IR_SYMBOLS)return 65535u;
        n=n*10+*p++-'0';
    }
    if(n>=IR_SYMBOLS||ident(*p))return 65535u;
    *end=p;return n;
}
static const char *iofn(unsigned int key)
{
    return key==9999?"fiochar":key==9998?"fiocmd":
           key==9997?"fiopath":key==9995?"fiowidth":0;
}
static int rewrite(void)
{
    int c;
    unsigned int n,id,pending=0;
    const char *p,*q,*fn;
    in_seek(&ir,0);
    if(!magic())return 0;
    for(;;){
        n=0;
        while((c=in_byte(&source))>=0&&c!='\n'){
            if(n+1==sizeof(c_line))return 0;
            c_line[n++]=c;
        }
        if(c<0){
            unsigned long v;
            return !n&&c==-1&&read_ir(&v)==IR_EOF;
        }
        c_line[n]=0;
        if(!strcmp(c_line,"int main()")||!strncmp(c_line,"int s",5)){
            if(!next_unit())return 0;
        }
        /* Only generator-produced scalar declarations are removed. */
        p=strchr(c_line,' ');
        if(p&&(id=local_id(p+1,&q))<IR_SYMBOLS&&mapping[id]&&
           !strcmp(q,";"))continue;
        /* Fold the constant marker assignment plus print into one
         * narrow call; avoid growing PCC's wide expression tree. */
        id=local_id(c_line,&q);
        if(id<IR_SYMBOLS&&(fn=iofn(mapping[id]))!=0&&*q=='='){
            const char *digits=++q;
            while(*q>='0'&&*q<='9')++q;
            if(q>digits&&(!strcmp(q,"L;")||!strcmp(q,";"))){
                if(!txt(fn)||!txt("(")||!out_bytes(&result,digits,q-digits)||!txt(");\n"))return 0;
                pending=mapping[id];continue;
            }
        }
        if(!strncmp(c_line,"fprint2(",8)&&
           (id=local_id(c_line+8,&q))<IR_SYMBOLS&&!strcmp(q,");")){
            unsigned int key=mapping[id];
            if(pending&&pending==key){pending=0;continue;}
            fn=iofn(key);
            if(fn){
                if(!txt(fn)||!txt("(g")||!emit_key(key)||!txt(");\n"))return 0;
                continue;
            }
        }
        if(pending)return 0;
        for(p=c_line;*p;){
            if((p==c_line||!ident(p[-1]))&&(id=local_id(p,&q))<IR_SYMBOLS&&mapping[id]){
                if(mapping[id]==9996){if(!txt("fioget()"))return 0;}
                else if(!txt("g")||!emit_key(mapping[id]))return 0;
                p=q;
            }else if(!out_byte(&result,*p++))return 0;
        }
        if(!out_byte(&result,'\n'))return 0;
    }
}
static int finish(void)
{
    int c;
    if(!globals())return 0;
    if(have_storage)return rewrite();
#ifdef F77_X80
    if(source.size<=PASS_LIMIT&&!strncmp(source_path,"/tmp/f77job/",12)&&
       !strncmp(result.path,"/tmp/f77job/",12)&&!vol->find(result.path)&&
       os->link((char*)source_path,(char*)result.path))return 1;
#endif
    while((c=in_byte(&source))>=0)if(!out_byte(&result,c))return 0;
    return c==-1;
}
#ifdef F77_X80
int program(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
    volatile int ok=0;
    if(argc!=4)return pass_error("usage: f77static semantic generated.c final.c");
    if(!in_open(&ir,argv[1]))return pass_error("f77static: IR input");
    if(!in_open(&source,argv[2])){in_close(&ir);return pass_error("f77static: C input");}
    if(!out_open(&result,argv[3])){in_close(&ir);in_close(&source);return pass_error("f77static: output");}
#ifdef F77_X80
    source_path=argv[2];
    fastinit();table_cache=fastalloc(512);
    if(table_cache&&!vol->find("/tmp/f7types")){
        farinit(1);table_open(&types,"/tmp/f7types",1,typemap,sizeof(typemap));
        if(!setjmp(table_trap))ok=finish();
        table_close(&types);
    }
#else
    ok=finish();
#endif
    in_close(&ir);in_close(&source);
    if(!out_end(&result,ok))return pass_error("f77static: incompatible common storage or invalid IR/C");
    pass_ok("F77STATIC OK");return 0;
}
