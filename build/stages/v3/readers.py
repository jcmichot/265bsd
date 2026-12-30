"""Build only the two VFS read overlays. Reuse WIP2 NETLIB verbatim."""
from pathlib import Path
from hashlib import sha256
import subprocess as sp
from installbin import binaries

def readers(original,replace,inode):
    out=Path('v3/out')
    assert not any(original[1026*512+0x58b3:1026*512+0x58b6])
    common=dict(binaries(original))['nfs'][16+0x2800:]
    symbols={s[2][1:]:int(s[1],16) for line in Path('tests/release39/labels').read_text().splitlines()
             if len(s:=line.split())==3 and s[0]=='al'}
    names='emit text number counters cursor slot failed mountedNFS fs cwd init parseip decimal rd wr stable block word putword source dataread sethigh setlow api chdir65 io auxblock bankmap bankCount'
    exports=['.export _%s : absolute = $%04X'%(key,symbols['_'+key]) for key in names.split()]
    (out/'entry.s').write_text('.setcpu "65C02"\n.import _client\n.segment "CODE"\njmp _client\n'+'\n'.join(exports)+'\n')
    src=Path('net3/fetch.c').read_text()
    src=src.replace('static u8 chunk',Path('v3/sector.inc').read_text()+'\nstatic u8 chunk')
    src=src.replace('transfer(2, nextPage++,','stage(nextPage++,')
    src=src.replace('    nextPage = 208;', '''    ramPages=0;
    if(amount==65536UL && !(WANTED&127) && REG(0x68b5)==MSLOT &&
       (REG(0x68b3)==96 || REG(0x68b3)==128) &&
       bankCount>=(REG(0x68b3)>>4)+1)
        ramPages=REG(0x68b3);
    nextPage=208;''')
    src=src.replace('    return ok;', '''    if(ok && ramPages) {
        if(used || nextPage!=336)return 0;
        REG(0x68b4)=ramPages;
    }
    return ok;''')
    (out/'reader.c').write_text(src)
    (out/'burst.s').write_bytes(Path('nfs3/burst.s').read_bytes())
    for name in ('nfsread','smbread'):
        opts=['-DSMB'] if name=='smbread' else []
        sp.run(['cl65','-t','none','--cpu','65c02','-Oirs','-I','net3','-I','kernel-src','-I','nfs3','-C','nfs3/net.cfg',*opts,'-o',out/name,out/'entry.s',out/'reader.c',out/'burst.s'],check=True)
        payload=(out/name).read_bytes().ljust(0x2800,b'\0')+common
        replace(inode('lib',name),payload.ljust(16384,b'\0'))
