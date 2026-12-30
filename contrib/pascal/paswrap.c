/* Only include numeric helpers used by this compilation. The original
 * PCC accepts wide scalar returns and a single wide argument. */
#include "passio.h"
#include "widecode.h"
static PassInput input;
static PassOutput dest;
static int ok = 1;
static void textout(const char *s)
{
    if (!out_bytes(&dest, s, strlen(s)))
        ok = 0;
}
static int translate(void)
{
    static const char *names[] = {"gl", "gs",     "gd",     "al", "asf",
                                  "ad", "wprint", "wfloat", "ix"};
    static char seen[9];
    char id[16];
    int i, n = 0, c;
    while ((c = in_byte(&input)) >= 0) {
        if (c >= 'a' && c <= 'z') {
            if (n < 15)
                id[n++] = c;
        } else if (n) {
            id[n] = 0;
            for (i = 0; i < 9; i++)
                if (!strcmp(names[i], id))
                    seen[i] = 1;
            n = 0;
        }
    }
    input.offset = input.count = input.cursor = 0;
    textout("long nl;float ns;double nd;\n");
    /* Check before conversion to a word. 65537 must not alias index 1. */
    if (seen[8])
        textout(
            "int ix(x) long x;{if(x>32767L||x< -32767L)return pcheck(1,1);return (int)x;}\n");
    if (seen[0])
        textout("long gl(i) int i;{get2(&nl,i);return nl;}\n");
    if (seen[1])
        textout("float gs(i) int i;{get2(&ns,i);return ns;}\n");
    if (seen[2])
        textout("double gd(i) int i;{get4(&nd,i);return nd;}\n");
    if (seen[3])
        textout("int al(x) long x;{nl=x;return argtwo(&nl);}\n");
    if (seen[4])
        textout("int asf(x) float x;{ns=x;return argtwo(&ns);}\n");
    if (seen[5])
        textout("int ad(x) double x;{nd=x;return argfour(&nd);}\n");
    if (seen[7])
        textout(wideout);
    if (seen[7])
        textout(widefmt);
    while ((c = in_byte(&input)) >= 0)
        if (!out_byte(&dest, c))
            return 0;
    return ok && c == -1;
}
#define PASS_MESSAGE "NUM WRAP OK"
#include "entry.h"
