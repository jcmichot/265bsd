/* MP1 provides a private command tail and a NULL-terminated env vector.
 * The current kernel flattens argv, so only whitespace boundaries survive. */
extern int __cdecl__ gnu_main(int argc,char **argv,char **env);
extern void __fastcall__ leave(unsigned char status);
static char *argv[82];
int entry(void){
    int argc=1;
    char *p=(char *)0x9d00;
    char *end=p+160;
    argv[0]="/bin/bash-2.05b";
    while(p<end && *p){
        while(p<end && (*p==' '||*p=='\t'))p++;
        if(p==end || !*p)break;
        argv[argc++]=p;
        if(argc==3&&argv[1][0]=='-'&&argv[1][1]=='c'&&!argv[1][2])break;
        while(p<end && *p && *p!=' ' && *p!='\t')p++;
        if(p==end)return 126;
        if(*p)*p++=0;
    }
    argv[argc]=0;
    return gnu_main(argc,argv,(char **)0x9da8);
}
void exit(int status){
    leave((unsigned char)status);
}
