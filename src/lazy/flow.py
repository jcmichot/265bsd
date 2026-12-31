"""Install sequential network readers in a copy of the validated disk."""
from pathlib import Path
import hashlib, subprocess, sys
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('lazy')
multi=incremental=True
v=Volume(bytearray(Path('265bsd-netperf.po').read_bytes()))
if hashlib.sha256(v.data).hexdigest()!='3fa48b78e2db0ae6ca8c2587eb3d58154231678224b54e2c30a76f042d5d4a63':
    raise SystemExit('Wrong input disk')
lib=v.entries(2)['lib']
builder=(out/'build.py').read_text()
exec(builder[builder.index('def install('):builder.index('for cs in (False,True):')].replace('0xb000 if multi','0xb3c0 if multi'))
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
    # A second broken exchange is common when the server is busy.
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

idx=read('net3/index.c')
# Clear the private continuation whenever a virtual inode is reassigned.
mapper=read(out/'map.inc').replace('"ranges.inc"', '"checkrange.inc"')
mapper=mapper.replace('RECORD->parent=', 'memset((u8*)RECORD+320,0,64);\n    RECORD->parent=')
overlay('netmap',idx[:idx.index('static u16 next')]+'static u8 *node;\n'+mapper)
exec(read(out/'nfsflow.py'))
exec(read(out/'continue.py'))
if '--ram-prefetch' in sys.argv:
    exec(read(out/'cacheflow.py'))
    plain=flow
    def flow(code,cs,smb):
        code=plain(code,cs,smb)
        if not smb:
            code=code[:code.index('    if(ok && ramPages)')]+ '    return ok;\n}\n'
        a=code.index('static u8 stage(')
        code=code[:a]+read(out/'cacheflow.inc')+code[code.index('static u8 chunk(',a):]
        # The 128 KiB V7 hash differs; invalidate the small cache at refill.
        return code.replace('    id=band-6;', '''    if(REG(0xeff6)<8)memset((void*)0xd8eb,0,256);
    id=band-6;''')
readers=builder[builder.index('for cs in (False,True):'):builder.index('        if incremental: continue')]
exec(readers.replace('overlay(reader,pendingReads(code,cs) if smb else code,cs,smb)','overlay(reader,flow(sequential(pendingReads(code,cs) if smb else code,cs,smb),cs,smb),cs,smb)'))
Path('flow.po').write_bytes(v.data)
