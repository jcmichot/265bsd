/* The scheduled BRK loader supplies a private 160-byte argument area.
 * Emit a single record where possible, including the final newline. */
#define ARGS ((char *)0x9d00)
char *strchr();
char *strrchr();
send(p,n)
char *p;
int n;
{
    int k;
    while(n>0) {
        k=write(1,p,n);
        if(k<=0 || k>n) exit(1);
        p+=k;
        n-=k;
    }
}
