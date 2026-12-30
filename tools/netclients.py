"""Rebuild the final generated clients without changing historical stage hashes."""
import re
import subprocess
from pathlib import Path
from aout import image

def routed(source):
    text = Path(source).read_text()
    text = text.replace('static u8 host[4]', 'u8 host[4]')
    # These addresses are checked by release44 before installing the clients.
    text = text.replace('#define ipaddr (os->ip4)', '#define ipaddr ((u8*)0x654c)')
    text = text.replace('#define macaddr (os->ether)', '#define macaddr ((u8*)0x6558)')
    text = text.replace('static u8 arpRequest(void)', '#include "nexthop.inc"\nstatic u8 arpRequest(void)')
    for part in ('frame+38,host,4','frame+28,host,4'):
        assert text.count(part)==1,source
        text=text.replace(part,part.replace('host','nextHop'))
    # Both generated readers and the standalone diagnostics used a fixed /24.
    pattern=r'memcmp\(host,ipaddr,3\)\|\|\s*!host\[3\]\|\|\s*host\[3\]==255\|\|(?:host\[3\]==ipaddr\[3\]|!memcmp\(host,ipaddr,4\))'
    text,count=re.subn(pattern,'!selectHop()',text)
    assert count==1,source
    return text.replace(' (local /24)','')

def build(programs):
    # Indexed stores issue a dummy read on the auto-increment data port.
    # Bind an absolute store just as for the bulk frame copy.
    for folder in ('v9','v12'):
        for file in ('crystal.s','lan.inc','fused.s'):
            path=Path(folder,file)
            if not path.exists():continue
            asm=path.read_text()
            if file=='lan.inc':
                # Bank 2, FIFO Ports high byte. REMPTY tracks queued RX
                # packets directly even when several frames shared an IRQ.
                irq = 'lda $c08c,x\n        and #1\n        beq failed'
                fifo = 'lda $c085,x\n        and #$80\n        bne failed'
                assert asm.count(irq) == 1, path
                asm = asm.replace(irq, fifo)
                asm=asm.replace('jsr _bindCrystal','sta writePort+1\n        jsr _bindCrystal')
                asm=asm.replace('stz $c088,x','lda #0\n        jsr writePort').replace('sta $c088,x','jsr writePort')
                asm+='\n.code\nwritePort: sta $c088\n        rts\n'
            Path('tmp5',file).write_text(asm)
    clients = [
        ('csdiag','v9/driver.c','v9/crystal.s',0xa800),
        ('csweb','tmp3/csget.c','v12/fused.s',0xa800),
        ('csget','tmp3/csget.c','v12/fused.s',0xa800),
        ('csnfs','tmp3/csnfs.c','v12/fused.s',0xaf00),
        ('cssmb','tmp3/cssmb.c','v12/fused.s',0xa7ac),
        ('csnfsmnt','v9/out/csnfsmnt.c','v9/crystal.s',0xaf00),
        ('cssmbmnt','v9/out/cssmbmnt.c','v9/crystal.s',0xaf00),
        ('cnfsrdr','v12/out/cnfsrdr.c','v12/fused.s',0xad78),
        ('csmbrdr','v12/out/csmbrdr.c','v12/crystal.s',0xaebc),
        ('d','v9/driver.c','v9/crystal.s',0xbfff),
        ('sessions','v9/driver.c','v9/crystal.s',0xbfff),
        ('pingloop','v9/driver.c','v9/crystal.s',0xbfff),
        ('ping','v9/driver.c','v9/crystal.s',0xbfff),
        ('csinet','v9/driver.c','v9/crystal.s',0xbfff),
    ]
    for name,source,driver,limit in clients:
        code=routed(source)
        reader=name.endswith('rdr')
        if name in ('csinet','d','ping','pingloop'):
            code=code[:code.index('static u8 ping(void)')]+code[code.index('static u8 parse('):code.index('static int diagnostic(')]
            code+='#include "csinet.inc"\n'
        if name=="csweb":
            fetch=Path("kernel-src/fetch.c").read_text()
            Path("tmp5/basic.inc").write_text(fetch[fetch.index("static u8 basic"):fetch.index("/* Ask for a plain")])
            code=(code[:code.index("static u8 command(char *verb")]+
                  code[code.index("static u8 download("):code.index("static u8 upload(")]+
                  '#include "web.inc"\n')
            code=code.replace("if(n && vol->write", "if(n && dest!=32769u && vol->write")
            code=code.replace('len=strstr((char*)DATA_BUF,', 'len=strstr((char*)DATA_BUF,"\\r\\nTransfer-Encoding:");if(len&&len<start)return 0;\n            len=strstr((char*)DATA_BUF,')
            code=code.replace("if(!len||len>=start)return 0;", "if(!len||len>=start)expected=0xffffffffUL;else{")
            code=code.replace("if(*end!=13)return 0;","if(*end!=13)return 0;}")
            code=code.replace("!http||position==expected", "expected==0xffffffffUL||position==expected")
        if name=='csnfs':
            code=code.replace('#define N3_READ_ONLY','')
            code=code.replace('static u8 transfer(char **args)', '#include "nfslegacy.inc"\nstatic u8 transfer(char **args)')
            code=code.replace('#ifndef N3_LEGACY', '#if 0')
            code=code.replace('#ifdef N3_LEGACY\n            if (!entry(name, 0, 0))\n                return 0;', """#if 1
            puts80(name);""")
            code=code.replace('    if(argc!=5', '    if(argc>=2&&argc!=5)return legacy(argc,argv);\n    if(argc!=5')
        if name in ('csnfs','cssmb'):
            code=code.replace("    if(n && vol->write", """    if(!dest){
        while(n--)putchar(*data++);
        return 1;
    }
    if(n && vol->write""")
            code=code.replace('    dest=vol->find(argv[4]);',"""    if(!strcmp(argv[4],"/dev/tty")){
        dest=0;
        ok=transfer(argv);
#ifndef CS_NFS
        if(ack)segment(17,0,0);
#endif
        return !ok;
    }
    dest=vol->find(argv[4]);""")
        if name.endswith('mnt'):
            code=code.replace("static u8 parentId", "static u8 browsing;\nstatic u8 parentId")
            code=code.replace("    if (!n || n > 14", """    if (browsing){
        putchar(dir?'d':'-');dec80(size,10);putchar(' ');puts80(name);
        return 1;
    }
    if (!n || n > 14""")
            code=code.replace('static u8 scan(void)', '#include "browse.inc"\nstatic u8 scan(void)')
            code=code.replace('    if (!strncmp(arg, "-o ro "', '    if (!strncmp(arg,"-L ",3))return browse(arg+3);\n    if (!strncmp(arg, "-o ro "')
        if name=='csdiag':
            code=code.replace('static u8 awaitPacket', '#include "socketview.inc"\nstatic u8 awaitPacket')
            code=code.replace('if(poll(proto))return 1;', """if(poll(proto))return 1;
        if(REG(0xc000)==148&&(proto==6||proto==17)){
            REG(0xc010)=0;
            endpointRow(proto==6?"tcp":"udp",local,host,remote,
                        proto==17?"BOUND":ack?"ESTABLISHED":"SYN_SENT");
            os->refresh();
        }""")
        if name=='sessions':
            # Reuse the stock restricted terminal and anonymous FTP commands.
            app=Path('kernel-src/transfer.c').read_text()
            shared=app[app.index('static int telchar'):app.index('static u8 samepeer')]
            shared+=app[app.index('static u8 ftpd'):app.index('void transfercmd')]
            Path('tmp5/transfer-app.inc').write_text(shared)
            code=(code[:code.index('static u8 ping(void)')]+
                  code[code.index('static u8 segment('):code.index('static u8 tcp(')]+
                  code[code.index('static u8 parse('):code.index('static int diagnostic(')]+
                  '#include "sessions.inc"\n')
        if name.startswith('ping'):
            code=code.replace("static u8 sendFrame", '#include "wizlease.inc"\n#include "macraw.inc"\nstatic u8 sendFrame')
            code=code.replace('if(lance){if(!lanSend','if(*os->monitor->slot)return rawSend(len);\n    if(lance){if(!lanSend')
            code=code.replace('if(lance){n=lanRead','if(*os->monitor->slot)return rawRecv();\n    if(lance){n=lanRead')
        src=Path('tmp5' ,name+'.c')
        src.write_text(code)
        dest=src.with_suffix('.raw')
        layout=src.with_suffix('.map')
        args=['cl65','-t','none','--cpu','65c02','-Os','-I','x80','-I','tmp5','-I','net3',
              '-I','kernel-src/native','-I','kernel-src','-I','nfs3',
              '-C','x80/x.cfg' if reader else 'v12/wide.cfg','-m',layout,'-o',dest]
        if name.startswith('ping'):args.extend(['-D','ICMP_TOOLS'])
        if name=='pingloop':args.extend(['-D','PING_LOOP'])
        if not reader and name!='d':args.extend(['-D','ROUTE_TABLE'])
        if name=='d': args.extend(['-D','LEASE_CLIENT'])
        if name.endswith('mnt'):
            args.extend(['-D','RAW_ARGS'])
        args.extend(['x80/start.s',src])
        if not reader:
            args.append('x80/lib.c')
        subprocess.run(args+["tmp5/"+Path(driver).name,'x80/nexthop.s'],check=True)
        end=next(int(r.split()[2],16) for r in layout.read_text().splitlines() if r.startswith('BSS '))
        print(name,hex(end),hex(limit),flush=True)
        assert end<limit,(name,hex(end))
        raw=dest.read_bytes()
        if reader:
            programs['/lib/'+name]=raw.ljust(16384,b'\0')
        else:
            folder='/lib/' if name in ('csinet','d','sessions','csweb') else '/bin/'
            programs[folder+name]=image(raw,4,entry=0x7000)

    import stream
    stream.build(programs)
