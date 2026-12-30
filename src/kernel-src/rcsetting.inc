/* Parse data only. No shell expansion, substitutions or commands.
 * The file stays in the X80 scratch window until the first DHCP packet.
 * Last assignment wins. Unknown keys belong to other services. */
#define RCFILE ((char*)0xb800u)
static char *setting(char *name) {
    char *p=RCFILE,*value="";
    u8 n=strlen(name);
    while(*p) {
        while(*p==' '||*p=='\t')p++;
        if(!strncmp(p,name,n)&&p[n]=='=')value=p+n+1;
        while(*p&&*p!='\n')p++;
        if(*p)p++;
    }
    return value;
}

/* Split only after all three lookups, keeping the other lines intact. */
static char *unquote(char *p) {
    char *end=p,quote=*p;
    if(!quote)return p;
    if(quote=='"'||quote==39) {
        end=++p;
        while(*end&&*end!='\n'&&*end!=quote)end++;
        if(*end!=quote)return "?";
    } else while(*end>' '&&*end!='#')end++;
    *end=0;
    return p;
}

