/* C89 translation phases: trigraphs, splicing, comments, directives. */
??=define ADD(a,b) ((a)+??/
(b))
/* before */ #define VAL 20 /* trailing */
#define MUL(a,b) ((a) * \
(b))
#if 0 /* ignored branch */
 /* comment
 #error NOT_A_DIRECTIVE
 */
#elif 1 /* trailing comment */
#define OK 1
#endif
#
#pragma unused_vendor_pragma
int main(void)
??<
    int a??(2??);
    a[0]=ADD(VAL,1); a[1]=MUL(3,7);
    if(a[0]+a[1]==42 && OK && "/*"[0]=='/' &&
       ('??-'==126) && ('??!'==124) && ('??''==94))
        puts("KROK");
    return 0;
??>
