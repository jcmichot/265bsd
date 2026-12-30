"""Recompile direct clients without altering the release source tree."""
from pathlib import Path
import tempfile,shutil,sys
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
        code=smb.read_text().replace('left > 1024 ? 1024','left > 1536 ? 1536')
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
        smb.write_text(code)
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
        for name,folder in [('smb','net3'),('nfs','nfs3')]:
            path=Path('netbase/out')/name
            linker.compile_command(root/folder/'command.c',path)
            raw=bytearray(path.read_bytes())
            raw[0x28c6:0x28c6+len(word)]=word
            programs[name]=raw
