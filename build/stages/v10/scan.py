"""Generate foreground CS scans and independent 16 KiB VFS readers."""
from pathlib import Path
import hashlib,subprocess
from clients import nfs,smb,out
from aout import image

def source(kind,reader):
    scan=Path('net3/scan.c').read_text()
    fetch=Path('net3/fetch.c').read_text()
    code=(smb() if kind=='smb' else nfs('reader-nfs.inc')).split('static u8 transfer(char')[0]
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
    body=body.replace('0xa7ac','0xafac').replace('4176','2128')
    return prefix+body+Path('v10/session.inc').read_text()+main

def build(install):
    for kind in ('nfs','smb'):
        name='cs'+kind+'mnt'
        src=out/(name+'.c')
        src.write_text(source(kind,False))
        install(name,src,0xaf00,'v10/crystal.s')
