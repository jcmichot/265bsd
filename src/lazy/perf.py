"""Install sequential network readers in a copy of the validated disk."""
from pathlib import Path
import hashlib, subprocess, sys
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('lazy')
multi=incremental=True
v=Volume(bytearray(Path('265bsd-02749.po').read_bytes()))
if hashlib.sha256(v.data).hexdigest()!='8eae98aceebff41f288da3e85cfb37d82c27158437de422f9d2a64da47237f3a':
    raise SystemExit('Wrong input disk')
lib=v.entries(2)['lib']
builder=(out/'build.py').read_text()
exec(builder[builder.index('def install('):builder.index('for cs in (False,True):')])
bands=read(out/'multi.py')
exec(bands[bands.index('def band('):].split('\nfor cs in')[0])

def sequential(code,cs,smb):
    if not smb:
        if not cs:
            # Hand each validated RPC payload directly to the sector writer.
            a=code.index('        if(held) {')
            code=code[:a]+code[code.index('        if (!n3RPC(2049',a):]
            a=code.index('        /* In a READ reply')
            code=code[:a]+'''        if(n3Error || (n && !chunk(rpcData,n)))return 0;
'''+code[code.index('        pos += n;',a):]
        return code
    # Keep one connection and file ID for all 128 sectors in the mount window.
    code=code.replace('8192UL','65536UL').replace(' start |= (u16)(REG(0x664b)&224)<<8;', '')
    code=code.replace('!=224','!=0').replace('=224;','=0;').replace('&224','&0')
    code=code.replace('208+((REG(0x664b)&0)>>1)', '208')
    # Allow more than one reconnect after a transient server error.
    # Retry a whole window so sectors from different opens are never mixed.
    code=code.replace('readLimit=512;', 'readLimit >>= 1;')
    code=code.replace('Recover once with', 'Recover with progressively smaller')

    code=code.replace('#define CAP 2048','#define CAP 2304')
    code=code.replace('readLimit=1024;', 'readLimit=2048;' if cs else 'readLimit=4096;')
    if not cs:
        # Split large READ replies at the SMB header, not TCP boundaries.
        code=code.replace('length>CAP','length>(commandId==8?4352:CAP)')
        code=code.replace('if(!exact(PDU,length))','if(!exact(PDU,length>CAP?80:length))')
        code=code.replace('status=D(PDU+8);','status=D(PDU+8);\n            if(length>CAP && status)return 0;')
        a=code.index('        if (!n || start < 80')
        code=code[:a]+'''        if (!n || start<80 || start>length || n>length-start) return 0;
        if (length>CAP) {
            u16 remaining=n, part;
            if (start>80 && !exact(PDU+80,start-80)) return 0;
            while (remaining) {
                part=remaining>2048?2048:remaining;
                if (!exact(PDU+80,part) || !chunk(PDU+80,part)) return 0;
                remaining-=part;
            }
            /* Consume any trailing alignment bytes before the next prefix. */
            part=length-start-n;
            if (part && (part>256 || !exact(PDU+80,part))) return 0;
        } else if (!chunk(PDU+start,n)) return 0;
'''+code[code.index('        pos += n;',a):]
    return code

readers=builder[builder.index('for cs in (False,True):'):builder.index('        if incremental: continue')]
exec(readers.replace('overlay(reader,pendingReads(code,cs) if smb else code,cs,smb)','overlay(reader,sequential(pendingReads(code,cs) if smb else code,cs,smb),cs,smb)'))
Path('perf.po').write_bytes(v.data)
