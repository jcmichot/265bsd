#define STR "A"
int main(void)
{
    char *p;
    p=STR /* comment */ "B"
      "\x43" "D" "\0" "F";
    if(sizeof("A" "" "B")!=3)return 1;
    if(sizeof("\x1" "2")!=3)return 2;
    if(p[0]!='A'||p[1]!='B'||p[2]!='C'||p[3]!='D')return 3;
    if(p[4]!=0||p[5]!='F'||p[6]!=0)return 4;
    puts80("KROK");return 0;
}
