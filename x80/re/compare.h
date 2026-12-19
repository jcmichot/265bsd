/* Shared V7 regex code. See contrib/v7/sed and LICENSE-Caldera.txt. */
static int ecmp(char *a,char *b,int n){
    while(n--)if(!*b||*a++!=*b++)return 0;
    return 1;
}
