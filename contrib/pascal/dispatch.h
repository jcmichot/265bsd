/* Recognize a structured numeric unit before selecting the make recipe.
 * Explicit {$wide} also opts an INTEGER-only source into this layout. */
#include "passio.h"
static PassInput srcfile;
static int numeric_recipe(const char *path, int model)
{
    int c, n = 0, quote = 0, comment = 0, wide = 0, structured = 0, files = 0, force = 0,
           prev = 0;
    int integerType = 0, compact = 0;
    int extended = 0, recordDepth = 0, heading = 0;
    char id[16];
    if (!in_open(&srcfile, path))
        return 0;
    while ((c = in_byte(&srcfile)) >= 0) {
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (quote) {
            if (c == 39)
                quote = 0;
            continue;
        }
        if (comment) {
            if (comment == 1 && c == '}') {
                id[n] = 0;
                if (!strcmp(id, "$wide"))
                    force = 1;
                n = 0;
                comment = 0;
            } else if (comment == 2 && prev == '*' && c == ')')
                comment = 0;
            else if (comment == 1 && n < 15)
                id[n++] = c;
            prev = c;
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            if (n < 15)
                id[n++] = c;
        } else {
            id[n] = 0;
            n = 0;
            /* Select the representation by declarations, not literal values.
             * For old programs using other Pascal families keep the WIP8
             * grammar, unless the user specifically selected wide mode. */
            if (!strcmp(id, "record"))
                recordDepth++;
            if (!strcmp(id, "end") && recordDepth)
                recordDepth--;
            if (!strcmp(id, "procedure") || !strcmp(id, "function")) {
                if (heading)
                    extended = 1;
                heading = 1;
            }
            if (!strcmp(id, "begin"))
                heading = 0;
            if (!strcmp(id, "set") || c == '^' || (recordDepth && !strcmp(id, "case")))
                extended = 1;
            if (!strcmp(id, "integer"))
                integerType = 1;
            if (!strcmp(id, "char") || !strcmp(id, "boolean") || !strcmp(id, "set") ||
                !strcmp(id, "case") || !strcmp(id, "with") || !strcmp(id, "forward") ||
                !strcmp(id, "text") || !strcmp(id, "label") || !strcmp(id, "goto") ||
                !strcmp(id, "new") || !strcmp(id, "dispose"))
                compact = 1;
            if (!strcmp(id, "longint") || !strcmp(id, "integer32") || !strcmp(id, "single") ||
                !strcmp(id, "double") || !strcmp(id, "real"))
                wide = 1;
            if (!strcmp(id, "array") || !strcmp(id, "record") || !strcmp(id, "procedure") ||
                !strcmp(id, "function"))
                structured = 1;
            if (!strcmp(id, "file"))
                files = 1;
            if (c == 39)
                quote = 1;
            if (c == '{')
                comment = 1;
            if (prev == '(' && c == '*')
                comment = 2;
        }
        prev = c;
    }
    in_close(&srcfile);
    if (model < 0)
        return 0;
    if (extended && !files)
        return 3;
    if (model > 0 || force || ((wide || (integerType && !compact)) && (structured || files)))
        return files ? 2 : 1;
    return 0;
}
