"""Build the RAMWorks MP1 image with a separate main-memory supervisor."""
from pathlib import Path
import re, struct, subprocess

here = Path(__file__).resolve().parent

def build(cfg, folder, count, objects, link, direct=0):
    def run(*cmd):
        subprocess.run(cmd, cwd=folder, check=True)

    # Keep writable tables out of the IO hole. The software stack grows
    # down from $8000 and the heap grows up in auxiliary language RAM.
    cfg = cfg.replace('value=$0300','value=$0000').replace('file="bank','file="auxbank').replace('MEMORY {','''MEMORY {
 LOW: file="low.bin",start=$0200,size=$7700;
 HIGH: file="high.bin",start=$a000,size=$2000;
 LC: file="",start=$d000,size=$2c00;''')
    cfg = cfg.replace('SEGMENTS {','''SEGMENTS {
 NEAR: load=LOW,type=ro;
 AUXDATA: load=HIGH,type=rw;
 AUXBSS: load=HIGH,type=bss;''')
    for section in ('RODATA','DATA','BSS'):
        region = 'LC' if section == 'BSS' else 'LOW'
        cfg = cfg.replace(' '+section+': load=RAM',' '+section+': load='+region)
    cfg = cfg.replace(" BSS: load=LC", " AUXLOW: load=LOW,type=bss;\n BSS: load=LC")
    for section, names in [
        ('DATA','lib_readline_keymaps builtins_builtins'),
        ('LOW','lib_readline_display bsd_cold input jobs subst trap y.tab pcomplete shell'),
        ('BSS','general lib_readline_rltty lib_readline_signals lib_readline_terminal lib_readline_vi_mode lib_sh_pathphys lib_sh_spell lib_sh_zread print_cmd lib_sh_shtty lib_termcap_tparam bsd_io execute_cmd variables bsd_entry lib_readline_text lib_sh_mailstat bashline lib_readline_input bsd_signals')]:
        for name in names.split():
            obj = name+'.c.o'
            source = (folder/(name+'.c.s')).read_text()
            segment = 'BSS' if section == 'LOW' else section
            source = re.sub(r'(?m)^\.segment\s+"'+segment+'"', '.segment "AUX'+section+'"',source)
            (folder/'split.s').write_text(source)
            run('ca65','--cpu','65c02','split.s','-o','aux_'+obj)
            objects[objects.index(obj)] = 'aux_'+obj
    if direct:
        if count>440:
            raise ValueError(f"{count} pages exceed 20 RAMWorks banks")
        cfg=cfg.replace('MEMORY {','MEMORY {\n MIRROR: file="direct",start=$9b00,size=$200,fill=yes;')
        cfg=cfg.replace('SEGMENTS {','SEGMENTS {\n DIRECT: load=MIRROR,type=ro;')
        for n in range(direct):
            slot=n%22
            base=2048*(slot+1+(slot>=18))
            cfg=cfg.replace(f'file="auxbank{n}",start=$9000',f'file="auxbank{n}",start={base}')
    (folder/'aux.cfg').write_text(cfg)
    if link('aux.cfg','aux',[]):
        raise SystemExit((folder/'aux.log').read_text()[-800:])
    memory = bytearray(65536)
    for address, name in [(512,'low.bin'),(0xa000,'high.bin'),(0x8000,'aux')]:
        data = (folder/name).read_bytes()
        memory[address:address+len(data)] = data
    if direct:
        # Sort the initial GNU table after relocation. The original
        # comparator orders ASCII names by strcmp, not locale.
        report=(folder/'aux.map').read_text()
        def word(symbol):
            addr=int(re.search(r'\b_'+symbol+r'\s+([A-F0-9]{6}) RLA',report)[1],16)
            return struct.unpack_from('<H',memory,addr)[0]
        base=word('shell_builtins')
        size=word('num_shell_builtins')*12
        def name_of(row):
            pos=int.from_bytes(row[:2],'little')
            return bytes(memory[pos:memory.index(0,pos)])
        rows=[memory[i:i+12] for i in range(base,base+size,12)]
        assert all(name_of(r) for r in rows)
        memory[base:base+size]=b''.join(sorted(rows,key=name_of))
    # Preserve the MP1 file layout. The loader can synthesize pages
    # proven empty after linking, without touching their disk blocks.
    (folder/'zero.bin').write_bytes(bytes(
        int(not any(memory[i:i+2048])) for i in range(0,65536,2048)))
    # Reserve the last 16 bytes of each immutable direct page.
    # Do not tag writable memory, library windows or callback tables.
    import hashlib
    pages = [(folder/f'auxbank{i}').read_bytes() for i in range(direct)]
    tag = hashlib.sha256(b''.join(pages)).digest()[:10]
    (folder/'tag.bin').write_bytes(tag)
    report = (folder/'aux.map').read_text()
    for i, data in enumerate(pages):
        row = re.search(rf'^MP{i}\s+\w+\s+\w+\s+(\w+)', report, re.M)
        if not row or int(row[1],16)>2032 or len(data)!=2048 or any(data[2032:]):
            raise ValueError(f'No trailer space in page {i}')
        # Four rotating byte sums. The verifier uses the same order.
        sums = [0]*4
        for offset, value in enumerate(data[:2032]):
            lane = offset % 4
            x = (sums[lane]+value) & 255
            sums[lane] = ((x << 1) & 255) | (x >> 7)
        trailer = tag + struct.pack('<H',0x8800+i) + bytes(sums)
        (folder/f'auxbank{i}').write_bytes(data[:2032]+trailer)
    load = re.search(r'\bldaxysp\s+([A-F0-9]{6}) RLA',report)[1]
    (folder/'load.inc').write_text('load_ax = $'+load+'\n')
    for name, address, size in [('bridge',0x9800,768),('launch',0x8000,4096)]:
        script = f'''MEMORY {{ RAM: file=%O,start={address},size={size},fill=yes; }}
SEGMENTS {{ CODE: load=RAM,type=ro; }}'''
        (folder/'loader.cfg').write_text(script)
        run('ca65','--cpu','65c02','-I',here,'-I',folder,'-D','FIRST='+str(count),'-D','DIRECT='+str(direct),'-o',name+'.o',here/(name+'.s'))
        run('ld65','-C','loader.cfg','-o',name,name+'.o','-Ln',name+'.lbl')
        if name == 'bridge':
            labels = (folder/'bridge.lbl').read_text()
            with (folder/'cache-addresses.inc').open('w') as stream:
                for symbol in ('resume', 'disk_read'):
                    address = re.search(r'al (\w+) \.'+symbol,labels)[1]
                    print(f'{symbol} = ${address}',file=stream)
    # A missing segment switch can silently leave a hole in a callback page.
    import json
    functions = json.loads((folder/"functions.json").read_text())
    start = json.loads((folder/"layout.json").read_text())["banks"]
    table = b"".join((folder/f"auxbank{i}").read_bytes() for i in range(start,start+(len(functions)+511)//512))
    report = (folder/"aux.map").read_text()
    targets = dict(re.findall(r"\b(G\d+)\s+([A-F0-9]{6}) RLA",report))
    for i, (_, name, bank, symbol) in enumerate(functions):
        if struct.unpack_from("<HH",table,i*4) != (bank,int(targets[symbol],16)):
            raise ValueError(f"Bad callback {i} for {name}")
    payload = b''.join((folder/f'auxbank{i}').read_bytes() for i in range(count))+memory
    header = struct.pack('<8H',0o407,4096,0,512,len(payload)>>16,0x8000,len(payload)&65535,1025)
    (folder/'aux.mp').write_bytes(header+(folder/'launch').read_bytes()+payload)
    # Separate test executable. Keep every byte of the real supervisor.
    run('ca65','--cpu','65c02','-o','child.o',here/'fork-test.s')
    run('ld65','-C','loader.cfg','-o','child','child.o')
    test = bytearray((folder/'aux.mp').read_bytes())
    test[-32768:-28672] = (folder/'child').read_bytes()
    (folder/'child.mp').write_bytes(test)
