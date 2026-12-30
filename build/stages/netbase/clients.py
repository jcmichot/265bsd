"""Link only the FTP/HTTP segments against the shipped 0.27.39 symbols."""
from pathlib import Path
import shutil,subprocess as sp
out=Path('netbase/out')
def symbols(file):
    return {s[2][1:]:int(s[1],16) for line in Path(file).read_text().splitlines()
            if len(s:=line.split())==3 and s[0]=='al'}
def link(name,source,original):
    src=out/(name+'.c')
    src.write_text(source)
    sp.run(['cc65','-t','none','--cpu','65c02','-Os','-I','kernel-src','-o',src.with_suffix('.s'),src],check=True)
    obj=src.with_suffix('.o')
    sp.run(['ca65','-t','none','--cpu','65c02','-o',obj,src.with_suffix('.s')],check=True)
    imports=sp.check_output(['od65','--dump-imports',obj],text=True)
    labels=symbols('tests/release39/labels')
    cfg='SYMBOLS {\n'
    for line in imports.splitlines():
        if 'Name:' in line:
            key=line.split('"')[1]
            addr=labels[key]
            if "\n"+key+":" in cfg:continue
            cfg+=f'{key}: type=export,value=${addr:x},addrsize={"zp" if addr<256 else "abs"};\n'
    regions={'FTP':(0x8600,0x2200),'FTPM':(0xad60,0x2a0),'FTPEX':(0xb800,0x800)} if name=='ftp' else {'FETCH':(0x8600,0x2200)}
    cfg+='}\nMEMORY {\n'
    for reg,(addr,size) in regions.items():
        cfg+=f'M{reg}:file="netbase/out/{reg}",start=${addr:x},size=${size:x};\n'
    cfg+='}\nSEGMENTS {\n'
    for reg in regions:
        if reg in ('FTP','FETCH'):
            cfg+=f'{reg}R:load=M{reg},type=ro;\n'
        cfg+=f'{reg}:load=M{reg},type=ro;\n'
    (out/'client.cfg').write_text(cfg+'}\n')
    sp.run(['ld65','-C',out/'client.cfg','-Ln',out/'client.lbl',obj],check=True)
    result=bytearray(original)
    for reg,(addr,_) in regions.items():
        data=(out/reg).read_bytes()
        start=16+addr-0x8000
        result[start:start+len(data)]=data
    entry=symbols(out/'client.lbl')['_'+name+'cmd']
    result[0x510:0x512]=entry.to_bytes(2,'little')
    return result

def rebuild(programs):
    for name,target in [('ftp','ftp'),('fetch','wget')]:
        src=Path('kernel-src/'+name+'.c').read_text()
        original=programs[target]
        assert link(name,src,original)==original, 'cc65 ABI mismatch'
        if name=='ftp':
            # RX/TX are idle during the data phase. The control FIFO must survive.
            header=Path('kernel-src/client.inc').read_text().replace('0xb400u','0xb300u').replace('0xb200u','0xb500u')
            src=src.replace('#include "client.inc"',header)
            src=src.replace('n=recvbuf(DATA,BUF,512);','n=recvbuf(DATA,PACKET,1024);')
            a,b=src.split('n=recvbuf(DATA,PACKET,1024);')
            b,c=b.split('/* Active mode',1)
            src=a+'n=recvbuf(DATA,PACKET,1024);'+b.replace('BUF','PACKET')+'/* Active mode'+c
        else:
            start=src.index('    u16 t=POLLS,n;',src.index('static u8 receiveFile'))
            end=src.index('/* The command line',start)
            src=src[:start]+Path('netbase/receive.inc').read_text()+src[end:]
        programs[target]=link(name,src,original)
