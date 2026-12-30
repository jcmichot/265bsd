/* V7 sh/msg.c, error.c et print.c. Voir contrib/v7-sh/LICENSE-Caldera.txt.
 * Diagnostic hors tube et redirection, comme sur le descripteur 2. */
char *shFile;
#pragma code-name(push,"DIAG")
#pragma rodata-name(push,"DIAG")
static const char *messages[]={
    "bad option(s)",
    "you have mail\n",
    "no space",
    "syntax error",
    "bad number",
    "parameter not set",
    "bad substitution",
    "cannot create",
    "illegal io",
    "restricted",
    "cannot make pipe",
    "cannot open",
    " - core dumped",
    "arg list too long",
    "text busy",
    "too big",
    "cannot execute",
    "not found",
    "bad file number",
    "cannot shift",
    "bad directory",
    "bad trap",
    "is read only",
    "is not an identifier",
};
u8 shfail(const char *subject,u8 msg){
    u16 out=output;
    u8 *dest=sink;
    output=0;sink=0;
    if(shFile){text(shFile);text(": ");}
    if(subject&&*subject){text(subject);text(": ");}
    text(messages[msg]);emit(10);
    output=out;sink=dest;
    return 1;
}
#pragma code-name(pop)
#pragma rodata-name(pop)
