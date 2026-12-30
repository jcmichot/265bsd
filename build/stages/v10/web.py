"""Link only the FTP/HTTP segments against the shipped 0.27.39 symbols."""
from pathlib import Path
import shutil,subprocess as sp
out=Path('v10/out')
def symbols(file):
    return {s[2][1:]:int(s[1],16) for line in Path(file).read_text().splitlines()
            if len(s:=line.split())==3 and s[0]=='al'}
def link(name,source,original):
    src=out/(name+'.c')
    src.write_text(source)
    sp.run(['cc65','-t','none','--cpu','65c02','-Os','-I','kernel-src','-I','.','-D','BSD65_SOURCE_TREE','-o',src.with_suffix('.s'),src],check=True)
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
        cfg+=f'M{reg}:file="v10/out/{reg}",start=${addr:x},size=${size:x};\n'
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

def install(vol,replace):
    # Reuse the release's URL parser, DNS, HTTP and passive FTP code.
    header=Path('kernel-src/client.inc').read_text().replace('0xb200u','0xbf00u').replace('0xb60','0xbe0')
    source=Path('kernel-src/fetch.c').read_text().replace('#include "client.inc"',header)
    source=source[:source.index('static u8 transmit')]+Path('v10/file.inc').read_text()+source[source.index('/* The command line'):]
    source=source.replace('0xb61','0xbe1')
    source=source.replace('void fetchcmd(','''#include "x80/abi.h"
extern Xapi api;
extern Metrics counters;
void fetchcmd(''')
    # Keep interactive sessions, credentials, resume, multi-file commands
    # and advanced paths with the original full client.
    source=source.replace('    failed=1;', '''    if(*cmd=='f'){
        char *verb=strchr(arg,' '), *name;
        if(!verb || *arg=='-' || (strncmp(verb," get ",5)&&strncmp(verb," put ",5))
           || !(name=strchr(verb+5,' ')) || !filename(name+1) ||
           strchr(verb+5,'/') || strchr(arg,'@')){
            api.command="/bin/ftpcli";
            counters.refresh=7;
            failed=0;
            return;
        }
    }
    failed=1;''')
    source=source.replace('path+=4;local=path;', '''path+=4;local=path;
        if(*cmd=='f'){
            p=strchr(path,' ');
            if(!p)goto syntax;
            *p++=0;
            if(put)path=p;
            else local=p;
        }''')
    original=vol.bytes(vol.entries(10)['wget'])
    web=link('fetch',source,original)
    assert len(web)==len(original)
    replace(10,'wget',web)
    ino=vol.entries(10)['ftp']
    old=vol.bytes(ino)
    mode=vol.word(vol.node(ino))
    vol.file(10,'ftpcli',old,mode)
    web[0x512:0x517]=b'ftp\0\0'
    import hashlib
    vol.file(10,'ftp',web,mode,hashlib.sha256(old).hexdigest())
