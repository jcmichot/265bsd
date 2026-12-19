"""Construction des images 0407 du port 65C02, après le lien cc65."""
from pathlib import Path
from struct import pack, unpack_from

OUT = Path('out')
DEMOS = 'consume fork hello proctest produce sigwatch spawn upper writer'.split()
RELOC = set('clear mem ticks echo sleep more pwd size uname hostname cp let expr cat wc tee basename dirname printf sum cmp touch sort uniq rev nl tac tr head rm mkdir rmdir'.split())
PROC = RELOC | set('join checkeq tsort cal comm factor primes fgrep look split random tty yes true false cut tail clocktest'.split())
NETWORK = {'NET':'ifconfig tcp udp listen', 'IP':'dhcp dns nslookup',
           'TRANSFER':'ftp ftpd telnet telnetd','NFS':'nfs'}

def image(raw, flags):
    size = len(raw)
    if flags & 2:
        size = unpack_from('<H',raw,len(raw)-2)[0]
    assert 0 < size <= len(raw) <= (16384 if flags & 20 else 7680)
    return pack('<8H',0o407,size,0,0,0,0x8000,len(raw)-size,flags) + raw

def build():
    labels = {row.split()[2]:int(row.split()[1],16)
              for row in (OUT/'labels').read_text().splitlines() if row.startswith('al ')}
    for path in list((OUT/'bin').iterdir()):
        if path.name in ('sh',*' '.join(NETWORK.values()).split()):
            continue
        flags = 68 if path.name=="ping" else 3 if path.name in RELOC else 1 if path.name in PROC else 4
        path.write_bytes(image(path.read_bytes(),flags))
    for name in DEMOS:
        p = OUT/name
        p.write_bytes(image(p.read_bytes(),0))
    for name in ('c65','c4rt','prodos','pcopy','shparse','b2lex','bash205'):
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
            raw=(entry.ljust(0x500,b'\0')+descriptor).ljust(0x600,b'\0')+code
            (OUT/'bin'/cmd).write_bytes(image(raw.ljust(0x2800,b'\0')+common,12))

if __name__=='__main__':
    build()
