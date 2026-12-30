/* Only plain ASCII words with no expansion or assignment syntax qualify.
 * Keep GNU function lookup, disabled builtins, traps and exit status intact. */
static int literal_builtin(SIMPLE_COM *cmd)
{
    WORD_LIST *w = cmd->words;
    const unsigned char *s;
    if (!w || cmd->redirects || cmd->flags || !w->word || !w->word->word)
        return 0;
    s = (const unsigned char *)w->word->word;
    if (strcmp((const char *)s,"echo") && strcmp((const char *)s,"pwd") &&
        strcmp((const char *)s,"true") && strcmp((const char *)s,"false"))
        return 0;
    for (; w; w = w->next) {
        if (!w->word || w->word->flags || !w->word->word) return 0;
        s = (const unsigned char *)w->word->word;
        if (!*s) return 0;
        for (; *s; ++s) {
            unsigned char c = *s;
            if ((c<'a'||c>'z') && (c<'A'||c>'Z') && (c<'0'||c>'9') &&
                c!='_' && c!='-' && c!='.' && c!='/') return 0;
        }
    }
    return 1;
}
