"""Rebuild VFS overlays, preserving the WIP7 entry points and NETLIB."""
from pathlib import Path
import subprocess as sp
from clients import nfs,smb,out
from aout import image

src=Path('v12')

def fetch():
    code=Path('net3/fetch.c').read_text()
    # INFO is only needed during setup. A short reply needs an independent
    # sector buffer across READs, even if a large packet overwrites INFO.
    code=code.replace('#define BUFFER ((u8 *)0xba00)','#define BUFFER ((u8 *)0x6900)')
    code=code.replace('static u8 chunk',(src/'sector.inc').read_text()+'\nstatic u8 chunk')
    code=code.replace('transfer(2, nextPage++,','stage(nextPage++,')
    code=code.replace('    nextPage = 208;', '''    ramPages=0;
    if(amount==65536UL && !(WANTED&127) && REG(0x68b5)==MSLOT &&
       (REG(0x68b3)==1 || REG(0x68b3)==128) &&
       bankCount>=(REG(0x68b3)>>4)+1)
        ramPages=REG(0x68b3);
    /* Hold the session for the complete tail if the disk slots
     * replaced by AUX can contain it. The original slot tag is private. */
    if((ramPages==128 && RECORD->size-start<=126976UL) ||
       (ramPages==1 && INFO->entries<24 && RECORD->size-start<=74240UL))
        amount=RECORD->size-start;
    nextPage=208;''')
    code=code.replace('transfer(2, nextPage, BUFFER)','stage(nextPage, BUFFER)')
    return code.replace('    return ok;', '''    if(ok && ramPages){
        if(nextPage<336)return 0;
        REG(0x68b4)=amount>65536UL?129:ramPages;
    }
    return ok;''')

def crystal(kind):
    code=smb() if kind=='smb' else nfs('reader-nfs.inc')
    code=code.split('static u8 transfer(char')[0].replace('#define SMB_COMMAND','')
    code=code.replace('0xba00u','0xb800u').replace('0xbc','0xb6')
    prefix=code[:code.index('static u16 dest;')]
    body=code[code.index('#ifndef CS_NFS'):]
    if kind=='smb':
        prefix='#define SMB\n'+prefix
        body=body.replace('0xa7ac','0xaebc')
    else:
        # Stage each full sector directly into SmartPort or RAMWorks.
        a=body.index('        if(held) {')
        body=body[:a]+body[body.index('        if (!n3RPC(2049, 1536))',a):]
        body=body[:body.index('        /* In a READ reply')]+'''        if(n3Error||(n&&!chunk(rpcData,n)))return 0;
'''+body[body.index('        pos += n;'):]
    prefix+='''
Xapi *os;
#define io(op,b,p) os->block(op,b,p)
#define bankCount (*os->banks)
#define auxblock(op,b,p,s) os->aux(op,b,p,s)
#include "layout.h"
'''
    code=fetch()
    prefix+=code[code.index('#define WANTED'):code.index('#ifdef SMB')]
    main=code[code.index('u8 client(void)'):].replace('client(void)','entry(void)')
    main=main.replace('    if (!transfer(1, 139','    os=(Xapi*)0x6494;\n    if (!transfer(1, 139')
    if kind=='smb':
        # Full replies can use the disk record scratch page. Save the path
        # before the first exchange. Only local scalars are needed later.
        prefix+='#define savedPath ((char*)0xbf10)\n'
        main=main.replace('    ok = remoteStart', '    strcpy(savedPath,RECORD->path);\n    ok = remoteStart').replace('remoteReadRange(RECORD->path','remoteReadRange(savedPath')
    return prefix.replace("bankmap[","os->monitor->bankmap[")+body+(src/'session.inc').read_text()+main

def link(name,code,crystal_card,limit):
    source=out/(name+'.c')
    source.write_text(code)
    entry,extra,cfg,opt=('x80/start.s','v12/crystal.s','x80/x.cfg','-Os') if crystal_card else ('v12/out/entry.s','v12/out/burst.s','nfs3/net.cfg','-Oirs')
    args=f'cl65 -t none --cpu 65c02 {opt} -I x80 -I net3 -I kernel-src/native -I kernel-src -I nfs3 -C {cfg} -m {out}/{name}.map -o {out}/{name} {entry} {source} {extra}'
    if name=='cnfsrdr':args=args.replace('crystal.s','fused.s')
    if name=='smbread':args+=' v12/store.s'
    sp.run(args.split(),check=True)
    end=next(int(r.split()[2],16) for r in (out/(name+'.map')).read_text().splitlines() if r.startswith('BSS '))
    print(name,hex(end),hex(limit))
    assert end<limit
    return (out/name).read_bytes()

def build(vol,replace):
    symbols={s[2][1:]:int(s[1],16) for line in Path('tests/release39/labels').read_text().splitlines()
             if len(s:=line.split())==3 and s[0]=='al'}
    names='emit text number counters cursor slot failed mountedNFS fs cwd init parseip decimal rd wr stable block word putword source dataread sethigh setlow api chdir65 io auxblock bankmap bankCount'
    exports=['.export _%s : absolute = $%04X'%(key,symbols['_'+key]) for key in names.split()]
    (out/'entry.s').write_text('.setcpu "65C02"\n.import _client\n.segment "CODE"\njmp _client\n'+'\n'.join(exports)+'\n')
    (out/'burst.s').write_bytes((src/'burst.s').read_bytes())
    lib=vol.entries(2)['lib']
    common=vol.bytes(vol.entries(10)['nfs'])[16+0x2800:]
    for kind in ('nfs','smb'):
        name='c'+kind+'rdr'
        data=link(name,crystal(kind),True,0xaebc if kind=='smb' else 0xad78)
        replace(lib,name,data.ljust(16384,b'\0'))
    # One 4 KiB SMB read lands on the page boundary at $AF00.
    backend=(src/'smb.inc').read_text().replace('0xa7ac','0xaeac')
    code='#define SMB\n'+fetch().replace('#include "smb.inc"',backend)
    code=code.replace('static u8 chunk',(src/'bulk.inc').read_text()+'\nstatic u8 chunk')
    code=code.replace('    u16 k;', '    u16 k;\n    if(storeAligned(data,n))return 1;',1)
    data=link('smbread',code,False,0xa800)
    replace(lib,'smbread',(data.ljust(0x2800,b'\0')+common).ljust(16384,b'\0'))
    code=fetch().replace('#include "backend.inc"',(src/'reader-nfs.inc').read_text())
    data=link('nfsread',code,False,0xa800)
    replace(lib,'nfsread',(data.ljust(0x2800,b'\0')+common).ljust(16384,b'\0'))
    code=Path('nfs3/command.c').read_text().replace('#include "backend.inc"',(src/'backend.inc').read_text())
    data=link('nfs',code,False,0xa800)
    replace(10,'nfs',image(data.ljust(0x2800,b'\0')+common,12))
