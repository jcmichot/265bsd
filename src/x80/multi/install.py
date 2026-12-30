"""Install a cross-compiled MB1 command in a fresh copy of the system disk."""
import argparse, hashlib, struct, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from installbin import Volume

def install(v, path):
    raw=path.read_bytes()
    name=path.name
    if len(raw)<12304 or raw[19:22]!=b'MB1':
        raise ValueError('missing MB1 bootstrap')
    if not name.isascii() or len(name)>14 or not name.replace('_','').isalnum():
        raise ValueError('invalid command name')
    hdr=struct.unpack_from('<8H',raw)
    if hdr!=(0o407,12288,0,0,0,0x8000,len(raw)-12304,1028):
        raise ValueError('invalid MB1 header')
    modules=struct.unpack_from('<H',raw,26)[0]
    cache=raw[23]
    minimum=raw[22]
    if modules>1024 or cache>modules or (modules and not cache) or not 3<=minimum<=64:
        raise ValueError('invalid module limits')
    if raw[38]&128:
        frames=(raw[38]&127)+1
        if not modules or frames>61 or minimum!=frames+2+(frames>6):
            raise ValueError('invalid adaptive frame reservation')
    dirs=v.entries(2)
    if modules<=12:
        if len(raw)!=12304+4096*modules or raw[28]:
            raise ValueError('invalid inline payload')
    else:
        stem=raw[28:38].decode('ascii')
        if len(raw)!=12304 or not stem.startswith('mb') or any(c not in '0123456789abcdef' for c in stem[2:]):
            raise ValueError('invalid external pack name')
        digest=hashlib.sha256()
        for i in range(0,modules,8):
            pack=path.with_name(stem+('%02x'%(i//8)))
            data=pack.read_bytes()
            if len(data)!=4096*min(8,modules-i):raise ValueError(pack.name)
            digest.update(data)
            v.file(dirs['lib'],pack.name,data,0o100444)
        if stem!='mb'+digest.hexdigest()[:8]:raise ValueError('pack mismatch')
    v.file(dirs['bin'],name,raw,0o101555)

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('source',type=Path)
    cli.add_argument('command',type=Path)
    cli.add_argument('destination',type=Path)
    args=cli.parse_args()
    volume=Volume(bytearray(args.source.read_bytes()))
    install(volume,args.command)
    with args.destination.open('xb') as f:f.write(volume.data)
