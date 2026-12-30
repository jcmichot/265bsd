/* MP1 provides a private command tail and a NULL-terminated env vector.
 * The current kernel flattens argv, so only whitespace boundaries survive. */
extern int __cdecl__ gnu_main(int argc,char **argv);
extern void __fastcall__ leave(unsigned char status);
static char *argv[82];
int entry(void){
    int argc=1;
    char *p=(char *)0x9d00;
    char *end=p+160;
    argv[0]="/usr/local/bin/hack";
    while(p<end && *p){
        while(p<end && (*p==' '||*p=='\t'))p++;
        if(p==end || !*p)break;
        argv[argc++]=p;
        while(p<end && *p && *p!=' ' && *p!='\t')p++;
        if(p==end)return 126;
        if(*p)*p++=0;
    }
    argv[argc]=0;
    return gnu_main(argc,argv);
}
void exit(int status){
    leave((unsigned char)status);
}
