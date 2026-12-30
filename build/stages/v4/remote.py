"""Recompile direct clients without altering the release source tree."""
from pathlib import Path
import tempfile,shutil,sys
sys.path.insert(0,"nfs3")
import build as linker

def rebuild_remote(programs,original,word):
    with tempfile.TemporaryDirectory() as work:
        root=Path(work)
        linker.ROOT=root
        (root/'rebuilt.po').write_bytes(original)
        (root/'kernel-src').symlink_to(Path('kernel-src').resolve())
        for directory in ('net3','nfs3'):
            shutil.copytree(directory,root/directory)
        (root/'net3/out').mkdir(exist_ok=True)
        shutil.copy('tests/release39/labels',root/'net3/out/labels')
        # SMB has one outstanding request. Consume the available prefix and
        # body in a single RX commit, retaining exact reads for short segments.
        smb=root/'net3/smb.inc'
        code=smb.read_text().replace('left > 1024 ? 1024','left > 2048 ? 2048')
        start=code.index('    if (!sendbuf(CTRL, PACKET, bytes + 4)')
        end=code.index('    if (memcmp(PDU',start)
        code=code[:start]+'''    {
        u16 got, t = POLLS;
        if (!sendbuf(CTRL, PACKET, bytes + 4))
            return 0;
        do {
            got = recvbuf(CTRL, PACKET, 2048);
            if (!got && (!--t || rd(CTRL + 3) != 0x17))
                return 0;
        } while (!got);
        if (got < 4) {
            if (!exact(PACKET + got, 4 - got))
                return 0;
            got = 4;
        }
        length = ((u16)PACKET[2] << 8) | PACKET[3];
        if (W(PACKET) || length < 66 || length > CAP || got > length + 4 ||
            !exact(PACKET + got, length + 4 - got))
            return 0;
    }
'''+code[end:]
        smb.write_text(align_smb(code))
        # One stable length read per poll. Preserve RPC/XID checks.
        nfs=root/'nfs3/backend.inc'
        code=nfs.read_text()
        start=code.index('    while (--t && !stable(CTRL + 38))')
        end=code.index('    if (count < 36',start)
        nfs.write_text(code[:start]+'''    do {
        count = recvbuf(CTRL, PACKET, cap);
        if (!count && !--t)
            return 0;
    } while (!count);
'''+code[end:])
        pair_nfs(nfs)
        # Keep the generated protocol sources available for review.
        for generated in (smb,nfs):
            shutil.copy(generated,Path('v4/out')/generated.name)
        for name,folder in [('smb','net3'),('nfs','nfs3')]:
            path=Path('v4/out')/name
            linker.compile_command(root/folder/'command.c',path)
            raw=bytearray(path.read_bytes())
            raw[0x28c6:0x28c6+len(word)]=word
            programs[name]=raw

def align_smb(code):
    # NETLIB ends at $ad57. Bias the frame by NBSS + SMB2 + READ header.
    # Accept a different DataOffset through the normal unaligned fallback.
    return code.replace('#define PDU ((u8 *)0xb004)', '''#undef PACKET
#define PACKET ((u8 *)0xafac)
#define PDU (PACKET + 4)''').replace('#define CAP 2048','#define CAP 2128')

def pair_nfs(path):
    # Keep datagrams below MTU. Hold two UDP replies in an aligned window.
    src=path.read_text().replace('0xb600u','0xba00u').replace('0xb8','0xbc')
    src=src.replace('static u8 *n3At', 'static u8 *replyBase=(u8*)0xaf78;\nstatic u8 *n3At')
    start=src.index('static u8 n3RPC')
    end=src.index('static ',start+10)
    src=src[:start]+src[start:end].replace('PACKET','replyBase')+src[end:]
    src=src.replace('u16 n, eof, want;', 'u16 n, eof, want, held=0;')
    src=src.replace('        if (!n3RPC(2049, 1536))\n            return 0;\n        if (n3Get())\n            n3Take(84);\n        n = n3Get();',
                    '''        if(held) {
            memcpy((u8*)0xb978,(u8*)0xb378,136);
            replyBase=(u8*)0xb378;
        }
        if (!n3RPC(2049, 1536))
            return 0;
        if (n3Get())
            n3Take(84);
        n = n3Get();''')
    start=src.index('        if (n3Error || (n && !chunk')
    end=src.index('        pos += n;',start)
    src=src[:start]+Path('v4/nfs.inc').read_text()+src[end:]
    path.write_text(src)
