"""Build the X80 CS8900A driver and check the compiler against stock ping."""
from pathlib import Path
from subprocess import run
from aout import image

def make_ping(original):
    out=Path('netbase/out')
    def compile(source,fast):
        (out/'ping.c').write_text(source)
        objects=['x80/start.s','netbase/out/ping.c','x80/lib.c']
        if fast:
            objects.append('netbase/crystal.s')
        run(['cl65','-t','none','--cpu','65c02','-Os','-I','x80','-I','kernel-src/native','-C','x80/x.cfg',
             '-Ln',out/'ping.lbl','-o',out/'ping',*objects],check=True)
        return image((out/'ping').read_bytes(),68)
    code=Path('x80/ping.c').read_text()
    assert compile(code,False)==original
    code=code.replace('static u8 frame[1520],host','''void __fastcall__ bindCrystal(u8 base);
void __fastcall__ csRead(u16 length);
void __fastcall__ csWrite(u16 length);
u16 __fastcall__ csSum(u8 *data, u16 length);
u8 frame[1520];
static u8 host''')
    a=code.index('    while(len>=2)')
    b=code.index('    while(sum>>16)',a)
    code=code[:a]+'    sum += csSum(p,len);\n'+code[b:]
    code=code.replace('    if(getreg(0)', '    bindCrystal((u8)(u16)port);\n    if(getreg(0)')
    code=code.replace('for(i=0;i<len;i++)port[i&1]=frame[i];','csWrite(len);')
    code=code.replace('for(i=0;i<n;i++)frame[i]=port[i&1];','csRead(n);').replace('u16 i,n;\n    if(!(getreg','u16 n;\n    if(!(getreg')
    return compile(code,True)
