"""Construction des images 0407 du port 65C02, après le lien cc65."""
from pathlib import Path
from struct import pack, unpack_from

OUT = Path('out')
DEMOS = 'consume fork hello proctest produce sigwatch spawn upper writer'.split()
NETWORK = {'NET':'ifconfig tcp udp listen', 'IP':'dhcp dns nslookup',
           'FETCH':'wget','FTP':'ftp','TRANSFER':'ftpd telnet telnetd','NFS':'nfs'}

def image(raw, flags, layout=None, *, entry=0x8000):
    if entry==0x7000:
        if flags!=4 or layout or not 0<len(raw)<=20480:
            raise ValueError("Invalid wide A_CALL image")
        return pack('<8H',0o407,len(raw),0,0,0,entry,0,4)+raw
    if entry!=0x8000:
        raise ValueError("Invalid entry")
    size = len(raw)
    if flags & 2:
        size = unpack_from('<H',raw,len(raw)-2)[0]
    assert 0 < size <= len(raw) <= (16384 if flags & 20 else 7680)
    data = bss = 0
    if layout and layout.exists():
        # Fixed origin. A certified classic startup can also run in AUX.
        # Only expose initialized and zero-fill segment sizes in Exec.
        segments = {}
        for row in layout.read_text().splitlines():
            if row.startswith(('DATA ', 'BSS ')):
                name, start, end, length, align = row.split()
                segments[name] = (int(start,16), int(length,16))
        data = segments.get('DATA',(0,0))[1]
        bss = segments.get('BSS',(0,0))[1]
        if data:
            assert segments['DATA'][0]+data == 0x8000+size, layout
        if bss:
            assert segments['BSS'][0] == 0x8000+size, layout
        assert bss!=512 and size+bss+(256 if flags & 2 else 0) <= 7424, layout
    # $9D00 argument window, with a 384-byte stack reserve enforced
    # by user.cfg. No second ld65 pass or runtime relocation is needed.
    if layout and layout.suffixes[-2:] == ['.brk', '.map']:
        if size + bss > 7040 or not raw.startswith(b'\x4c\x06\x80'):
            raise ValueError(f'Invalid classic BRK startup or footprint: {layout}')
        flags = 3
    return pack('<8H',0o407,size-data,data,bss,0,0x8000,len(raw)-size,flags)+raw

def build():
    labels = {row.split()[2]:int(row.split()[1],16)
              for row in (OUT/'labels').read_text().splitlines() if row.startswith('al ')}
    for path in list((OUT/'bin').iterdir()):
        if path.name in ('sh',*' '.join(NETWORK.values()).split()):
            continue
        # Only the scheduled startup emits a user.cfg map.  X80 and
        # protocol overlays have separate entry and return conventions.
        layout = OUT / (path.name+'.brk.map')
        scheduled = layout.is_file() or path.name == 'clocktest'
        flags = 68 if path.name == 'ping' else 1 if scheduled else 4
        wide = (OUT/(path.name+'.wide.map')).is_file()
        path.write_bytes(image(path.read_bytes(),flags,layout if scheduled else None,
                               entry=0x7000 if wide else 0x8000))
    for name in DEMOS:
        p = OUT/name
        p.write_bytes(image(p.read_bytes(),0))
    for name in ('c65','c4rt','prodos','doswrite','pcopy','shparse','b2lex','bash205'):
        p = OUT/name
        p.write_bytes(image(p.read_bytes(),4))
    # Les fonctions de protocole et le pilote commun ne sont lus qu'à exec.
    entry=(OUT/'NETSTART').read_bytes()
    common=(OUT/'NETLIB').read_bytes()
    assert labels['._netStart']==0x8000 and len(entry)<=0x500
    for module,commands in NETWORK.items():
        code=(OUT/module).read_bytes()
        assert len(code)<=0x2200
        for cmd in commands.split():
            descriptor=pack('<H',labels['._'+module.lower()+'cmd'])+cmd.encode()+b'\0'
            burst=(OUT/"BURST").read_bytes()
            assert len(descriptor)<=32 and len(burst)<=224
            raw=entry.ljust(0x500,bytes(1))+descriptor.ljust(32,bytes(1))+burst
            raw=raw.ljust(0x600,bytes(1))+code
            raw=raw.ljust(0x2800,b'\0')+common
            if module=='FTP':
                assert len(entry)<=0x140 and len(common)<=0x560
                raw=raw.ljust(0x2d60,b'\0')+(OUT/'FTPM').read_bytes()
                raw=raw.ljust(0x3800,b'\0')+(OUT/'FTPEX').read_bytes()
            (OUT/'bin'/cmd).write_bytes(image(raw,12))

if __name__=='__main__':
    build()
