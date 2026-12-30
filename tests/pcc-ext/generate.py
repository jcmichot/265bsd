"""Generate deterministic K&R boundary probes for the guest compiler."""
from pathlib import Path
def save(name,code):
    Path(__file__).with_name(name+'.c').write_text(code+'\n')
save('aliases',''.join('typedef int T%d;\n'%i for i in range(512))+'main(){T511 v;v=17;if(v==17)puts80("KROK");return 0;}')
save('constants','enum E {\n'+',\n'.join('C%d'%i for i in range(512))+'};\nmain(){if(C511==511)puts80("KROK");return 0;}')
save('names','int abcdefghijklmnopqrstuvwxyz12345;\nint abcdefghijklmnopqrstuvwxyz12346;\nmain(){abcdefghijklmnopqrstuvwxyz12345=5;abcdefghijklmnopqrstuvwxyz12346=8;\nif(abcdefghijklmnopqrstuvwxyz12345+abcdefghijklmnopqrstuvwxyz12346==13)puts80("KROK");return 0;}')
save('records',''.join('%s R%d {int a,b,c,d,e,f,g,h;};\n'%('union' if i%2 else 'struct',i) for i in range(128))+'''struct R0 a;
struct R126 b;
union R127 c;
main(){
    a.a=3;b.h=5;c.b=7;
    if(a.a+b.h+c.a==15 && sizeof(b)==16 && sizeof(c)==2)puts80("KROK");
    return 0;
}''')
save('large','''struct box {char pad[12000]; int value;};
struct box b;
main(){
    b.pad[11999]=4;b.value=257;
    if(sizeof(b)==12002 && b.pad[11999]+b.value==261)puts80("KROK");
    return 0;
}''')
save('stack','''rec(n)
int n;
{
    char bytes[2000];
    int data[16];
    bytes[1999]=n;data[15]=n*3;
    if(n)return rec(n-1)+bytes[1999]+data[15];
    return 0;
}
main(){if(rec(3)==24 && rec(3)==24)puts80("KROK");return 0;}''')
save('scalar','main(){int '+','.join('s%d'%i for i in range(60))+';\ns0=8;s59=19;if(s0+s59==27)puts80("KROK");return 0;}')
save('frame8','main(){char arena[8192];arena[0]=7;arena[8191]=9;\nif(sizeof(arena)==8192 && arena[0]+arena[8191]==16)puts80("KROK");return 0;}')
