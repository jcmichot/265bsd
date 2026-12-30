"""Pack PCC multi-entry objects under the linker's one-symbol index."""
from pathlib import Path
from struct import unpack_from, pack
here = Path(__file__).parent
public = "getpwent getpwnam getpwuid setpwent endpwent getpw getgrent getgrnam getgrgid setgrent endgrent".split()

def shared(blob, base, names):
    # Keeping private symbols local prevents collisions with user variables.
    obj = bytearray(blob)
    syms = unpack_from('<H',obj,8)[0]
    targets = {}
    anchor = None
    for pos in range(len(obj)-syms,len(obj)-6,16):
        addr, kind, name = unpack_from('<Hc13s',obj,pos)
        if kind != b'T':
            continue
        name = name.rstrip(b'\0').decode()[1:]
        if name == base:
            anchor = addr
        else:
            obj[pos+2] = ord('t')
        if name in names:
            targets[name] = addr
    assert anchor is not None and set(names) == set(targets)
    yield base,bytes(obj)
    for name in names:
        # A tail jump leaves the PCC argument stack and AX untouched.
        delta = targets[name]-anchor
        assert delta>=0
        table = pack('<Hc13sHc13s4sH',0,b'T',('_'+name).encode(),
                     0,b'U',('_'+base).encode(),b'N65!',2)
        yield name, (pack('<8H',0o407,3,0,0,len(table),0,6,128)
                     + b'\x4c\0\0' + pack('<HBBH',1,0,1,delta) + table)

def accounts(io=None):
    yield from shared((here/'acct.obj').read_bytes(),'dbnum',public)
    yield from shared(io or (here/'dbio.obj').read_bytes(),'dbreset',['dbbyte'])
