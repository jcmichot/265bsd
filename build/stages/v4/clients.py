"""Link only the FTP/HTTP segments against the shipped 0.27.39 symbols."""
from pathlib import Path
import shutil,subprocess as sp
out=Path('v4/out')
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
        cfg+=f'M{reg}:file="v4/out/{reg}",start=${addr:x},size=${size:x};\n'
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

def ftp(program):
    # FTPM ends at $afb4 on this ABI. Use its last 64 spare bytes for
    # the independent reply FIFO, leaving all $b000..b5ff for binary IO.
    src=Path('kernel-src/ftp.c').read_text()
    header=Path('kernel-src/client.inc').read_text().replace('0xb200u','0xafc0u').replace('CTRL,CHUNK,256','CTRL,CHUNK,64')
    src=src.replace('#include "client.inc"',header)
    src=src.replace('u16 n,i,t=POLLS,m;', 'u16 n,i,t=POLLS,m,held=0;')
    src=src.replace('BUF,asciiMode?256:512','asciiMode?BUF:PACKET,asciiMode?256:1536').replace('!n||n>512','!n||n>1536').replace('sendbuf(DATA,BUF,n)','sendbuf(DATA,PACKET,n)')
    a,b=src.split('        n=recvbuf(DATA,BUF,512);')
    b=b[b.index('        if(kind==EXPAND)'):]
    b,c=b.split('/* Active mode',1)
    src=a+Path('v4/ftp.inc').read_text()+b.replace('BUF','PACKET')+'/* Active mode'+c
    result=link('ftp',src,program)
    assert (out/'FTPM').stat().st_size<=0x260
    return result

def install(disk):
    from installbin import binaries,Volume
    from remote import rebuild_remote
    names=('ftp','smb','nfs')
    programs={k:bytearray(b) for k,b in binaries(disk) if k in names}
    programs['ftp']=ftp(programs['ftp'])
    original=Path('265bsd-02739.po').read_bytes()
    rebuild_remote(programs,original,programs['nfs'][0x28c6:0x28c6+54])
    vol=Volume(disk)
    for name,data in programs.items():
        inode=vol.entries(10)[name]
        assert len(data)==vol.size(inode)
        for i,block in enumerate(vol.blocks(inode)):
            part=data[512*i:512*i+512]
            disk[block*512:block*512+len(part)]=part
        assert vol.bytes(inode)==data
