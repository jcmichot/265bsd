"""Generate foreground CS scans and independent 16 KiB VFS readers."""
from pathlib import Path
import hashlib,subprocess
from clients import nfs,smb,out
from aout import image

def source(kind,reader):
    scan=Path('net3/scan.c').read_text()
    fetch=Path('net3/fetch.c').read_text()
    code=(smb if kind=='smb' else nfs)().split('static u8 transfer(char')[0]
    code=code.replace('#define SMB_COMMAND','').replace('0xba00u','0xb800u').replace('0xbc','0xb6')
    prefix=code[:code.index('static u16 dest;')]
    body=code[code.index('#ifndef CS_NFS'):]
    if kind=='smb':
        prefix='#define SMB\n'+prefix
    else:
        # Sector staging already batches writes. No second receive buffer.
        if reader:
            body=body[:body.index('        if(held) {')]+body[body.index('        if (!n3RPC(2049, 1536))',body.index('        if(held) {')):]
            body=body[:body.index('        /* In a READ reply')]+'''        if(n3Error||(n&&!chunk(rpcData,n)))return 0;
'''+body[body.index('        pos += n;'):]
    prefix+='''
#define io(op,b,p) os->block(op,b,p)
#define fs vol
#define text(s) outs(s)
#define cwd (*os->cwd)
#include "layout.h"
'''
    if reader:
        prefix+='Xapi *os;\n'+fetch[fetch.index('#define WANTED'):fetch.index('#ifdef SMB')]
        main=fetch[fetch.index('u8 client(void)'):].replace('client(void)','entry(void)').replace('    if (!transfer(1, 139','    os=(Xapi*)0x6494;\n    if (!transfer(1, 139')
    else:
        prefix=prefix.replace('#define FETCH_ONLY','').replace('#define N3_READ_ONLY','#define N3_LIST_ONLY')
        prefix+=scan[scan.index('static u8 parentId'):scan.index('#ifdef SMB')].replace('entry(','addEntry(')
        body=body.replace('entry(','addEntry(')
        main=scan[scan.index('#ifdef SMB'):].replace('#include "smb.inc"','').replace('#include "backend.inc"','')
        main=main.replace("arg = INFO->spec;","strcpy(os->consoleLine,INFO->spec); arg=os->consoleLine;")
        main=main.replace('u8 client(Xapi *os)','int program(int argc,char **argv)')
        main=main[:main.index('    REG(0x7100)')]+'''    os->arguments=os->consoleLine;
    os->arguments[0]='A'+i;
    os->arguments[1]=0;
    os->command="/bin/csindex";
'''+main[main.index('    os->monitor'):]
    return prefix+body+Path('v6/session.inc').read_text()+main

def build(vol,install):
    files=vol.entries(10)
    mount=vol.bytes(files['mount'])
    index=vol.bytes(files['netindex'])
    for kind in ('nfs','smb'):
        scan='cs'+kind+'mnt'
        reader='c'+kind+'rdr'
        mux='sel'+kind
        for read,name in ((True,reader),(False,scan)):
            src=out/(name+'.c')
            src.write_text(source(kind,read))
            if not read:
                install(name,src,0xaf00,'v6/crystal.s')
                continue
            args=f'cl65 -t none --cpu 65c02 -Os -I x80 -I kernel-src/native -I net3 -C x80/x.cfg -m {out}/{name}.map -o {out}/{name} x80/start.s {src} v6/crystal.s'
            subprocess.run(args.split(),check=True)
            end=next(int(r.split()[2],16) for r in (out/(name+'.map')).read_text().splitlines() if r.startswith('BSS '))
            print(name,hex(end))
            assert end<0xaf00
            vol.file(vol.entries(2)['lib'],name,(out/name).read_bytes().ljust(16384,b'\0'),0o100444)
        original='/bin/'+kind+'mount'
        src=out/(mux+'.c')
        src.write_text(f'#define ORIGINAL "{original}"\n#define CRYSTAL "/bin/{scan}"\n'+Path('v6/mux.c').read_text())
        args=f'cl65 -t none --cpu 65c02 -Os -D RAW_ARGS -I x80 -I kernel-src/native -C x80/x.cfg -o {out}/{mux} x80/start.s {src} x80/lib.c'
        subprocess.run(args.split(),check=True)
        vol.file(10,mux,image((out/mux).read_bytes(),4),0o101555)
        assert mount.count(original.encode())==1
        mount=mount.replace(original.encode(),('/bin/'+mux).encode().ljust(len(original),b'\0'))
        index=index.replace(('/lib/'+kind+'read').encode(),('/lib/'+reader).encode())
    # Index generation uses no W5100 primitives. Clear A_NET to avoid ping dispatch.
    assert index[14]==12
    index=index[:14]+bytes([4])+index[15:]
    vol.file(10,'csindex',index,0o101555)
    vol.file(10,'mount',mount,0o101555,hashlib.sha256(vol.bytes(files['mount'])).hexdigest())
