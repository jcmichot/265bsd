#include "../out/bashhelp.h"
#ifdef BASH205
#undef SHELL_VERSION
#define SHELL_VERSION "2.05b"
#endif
/* Le texte de mkbuiltins peut documenter des options absentes du port.
 * Les syntaxes réduites ont leur propre fiche. */
static const char *localHelp[]={
    "alias [name[=value]]","unalias name","break","continue",
    "function name { commands; }","help [name]","read name",
    "set [-x|+x|-u|+u]","let expression",0
};
static u8 print_usage(const char **table,const char *name){
    u8 n=strlen(name),found=0;
    const char *s;
    while((s=*table++)!=0){
        if(!n||(!strncmp(s,name,n)&&(!s[n]||s[n]==' '))){
            api->print(s);api->put(10);found=1;
        }
    }
    return found;
}
static void help(const char *name){
    u8 found=print_usage(usage,name);
    if(!print_usage(localHelp,name)&&!found)api->print("bash: no help for this topic\n");
}
