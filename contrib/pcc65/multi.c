sum(a,b) int a,b; {
    int i,s;
    s=a;
    for(i=0;i<b;i++)s+=1;
    return s;
}
main(){char t[8]; strcpy(t,"APPLE");putchar(sum(60,5));puts(t);}
