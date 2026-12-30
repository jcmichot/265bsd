"""Install demand-driven network readers after the normal disk build."""
from pathlib import Path
import subprocess, sys, hashlib
sys.path.insert(0,'tools')
from installbin import Volume
from aout import image
out=Path('lazy')
# A pinned incremental input skips independent overlays that are already installed.
multi = sys.argv[1:] == ['--multijob']
incremental = multi or sys.argv[1:] == ['--smb-ctrl']
if multi:
    exec((out/'multi.py').read_text())
else:
    source_disk = '265bsd-smb-ctrl.po' if incremental else 'rebuilt.po'
    v=Volume(bytearray(Path(source_disk).read_bytes()))
    if incremental and hashlib.sha256(v.data).hexdigest() != '76757f0563c48ad24a167b8acd594dee7638166eab62b3fc35aa2ec1802bc7fd':
        raise SystemExit('Incorrect incremental input')
    if not incremental and hashlib.sha256(v.data).hexdigest() != 'ac17d57a9fa63aaed3ded0cfeb36d223cc783db4c3ccbc5d8168cef83eb96f89':
        raise SystemExit('Unexpected kernel or disk layout, refusing binary patches')
    if not incremental: assert v.data[0x81881:0x81888] == bytes.fromhex('69cb85888a69f3')
    lib=v.entries(2)['lib']
def install(n,data,d=10):
    i=v.entries(d).get(n)
    v.file(d,n,data,v.word(v.node(i)) if i else 0o100444,
           hashlib.sha256(v.bytes(i)).hexdigest() if i else None)
def run(cmd):
    subprocess.run(cmd.split(),check=True)
def read(p):
    return Path(p).read_text()
def routed(code):
    marker='static u8 remoteStart(char *spec){'
    assert marker in code and '!arpRequest()||!awaitPacket(0)' in code
    # UDP retries reuse the original transaction ID. Rebuild the IP
    # and UDP headers on each try as the input FIFO shares frame[].
    code=code.replace('remote=port;\n    header(17,n3Length+8);', 'remote=port;\n    {\n    u8 retries=3;\n    do {\n    header(17,n3Length+8);')
    code=code.replace('if(!sendFrame(n3Length+42)||!awaitPacket(17)||iplen>cap)return 0;', 'if(sendFrame(n3Length+42) && awaitPacket(17))break;\n    } while (--retries);\n    if(!retries || iplen>cap)return 0;\n    }')
    return code.replace(marker, read(out/'retry.inc')+marker).replace(
        '!arpRequest()||!awaitPacket(0)', '!resolvePeer()')

def cc(name,code,args,limit=0xc000):
    p=out/name
    Path(str(p)+'.c').write_text(code)
    run(f'cl65 -t none --cpu 65c02 -I x80 -I tmp5 -I net3 -I kernel-src/native -I kernel-src -I nfs3 -m {p}.map -o {p} '+args.replace(' SOURCE',' '+str(p)+'.c'))
    end=next((int(s.split()[2],16) for s in read(str(p)+'.map').splitlines() if s.startswith('BSS ')),0)
    print(name,hex(end),flush=True)
    assert end<limit
    return p.read_bytes()
def net(name,code,flags='',listing=False):
    p=out/name
    Path(str(p)+'.c').write_text(code)
    run(f'python3 nfs3/build.py {p}.c {p} -I {Path("net3").resolve()} -DMOUNT_DIAGNOSTICS {flags}')
    if listing: v.file(lib,name,p.read_bytes(),0o101555)
    else: install(name,p.read_bytes())
(out/"backend.inc").write_text(read("nfs3/backend.inc").replace("!n3Describe(name, len)", "!(flags&2 ? n3Describe(name,len) : entry(name,0,0))"))
common=v.bytes(v.entries(10)['nfs'])[16+0x2800:]
def overlay(name,code,cs=False,smb=False):
    if cs:
        driver='crystal' if smb else 'fused'
        raw=cc(name,code,f'-Os -C x80/x.cfg x80/start.s SOURCE tmp5/{driver}.s x80/nexthop.s',(0xb000 if multi else 0xaebc) if smb else 0xad78)
    else:
        raw=cc(name,code,'-Oirs -C nfs3/net.cfg v12/out/entry.s SOURCE v12/out/burst.s'+(' v12/store.s' if smb else ''),0xa800)
        raw=raw.ljust(0x2800,b'\0')+common
    assert len(raw)<=16384
    install(name,raw.ljust(16384,b'\0'),lib)

exec(read(out/'netjob.py'))
exec(read(out/'dirbuild.py'))
for cs in (False,True):
    for proto in ('nfs','smb'):
        smb=proto=='smb'
        reader='c'+proto+'rdr' if cs else proto+'read'
        code=read(('tmp5/' if cs else 'v12/out/')+reader+'.c')
        if cs:
            code=routed(code)
        fn='u8 entry(void)' if cs else 'u8 client(void)'
        code=code.replace(fn,'#undef RECORD\n#define RECORD ((struct Record*)0xba00)\n'+fn)
        if not multi:
            stat=code[:code.index(fn)].replace('dir ? 1 : 64','0')
            stat+=('\n#define SMB_LOOKUP\n' if smb else '\n')+read(out/'stat.inc')
            stat+=read(out/'capacity.inc')
            stat+=fn+'{'+('os=(Xapi*)0x6494;' if cs else '')+'return WANTED==0x0801 ? capacity() : lookupObject();}\n'
            overlay(('c' if cs else '')+proto+'stat',stat,cs,smb)
            if incremental and not smb: continue
        code=code[:code.index('ramPages=0;')]+'ramPages=0;\n    '+code[code.index('nextPage=208;'):]
        code=code.replace('!record(id, 0)','!transfer(1,id==30 ? 4 : 2+id,RECORD)').replace('0xbf10','0x6900')
        if 'remoteReadRange(RECORD->path' in code:
            code=code.replace('ok = remoteStart(INFO->spec)', 'strcpy((char*)BUFFER,RECORD->path);\n    ok = remoteStart(INFO->spec)').replace('remoteReadRange(RECORD->path','remoteReadRange((char*)BUFFER')
        # Read the aligned 64 KiB window from the V7 transfer cursor.
        code=code.replace('u32 start = (WANTED & 128) ? 65536UL : 0;',
                          'u32 start = (u32)U16(0x664c) << 16;')
        first=code.index('    id = INFO->owner[band];')
        last=code.index('    if (id <',first)
        code=code[:first]+read(out/'window.inc')+code[last:]
        if smb:
            code='static unsigned int readLimit;\n'+code
            code=code.replace('left > 4096 ? 4096 : (u16)left','left > readLimit ? readLimit : (u16)left')
            first=code.index('nextPage=208;')
            last=code.index('    if (ok && used)',first)
            code=code[:first]+read(out/'smbwindow.inc')+code[last:]
        # Abort an outstanding window at the next packet boundary.
        # Leave the strobe for the command, so cancellation is not an I/O error.
        code=code.replace('REG(0xc010)=0;return 0;', 'return 0;')
        code=code.replace('while (left) {','while (left) { if(REG(0xc000)==0x83)return 0;')
        if multi:
            code = band(code, smb)
        overlay(reader,pendingReads(code,cs) if smb else code,cs,smb)
        if incremental: continue
        name='cs'+proto+'mnt' if cs else proto+'mount'
        code=read('tmp5/'+name+'.c' if cs else 'net3/scan.c')
        if cs:
            code=routed(code)
        directory_reader(code,cs,smb,proto)
        pos=code.index('static u8 '+('addEntry' if cs else 'entry')+'(')
        code=code[:pos]+read(out/'format.inc')+code[pos:code.index('{',pos)]+'{ showEntry(name,dir,size); return 1; }'+code[code.index('\n}',pos)+2:]
        code=code.replace('prefix[58]','prefix[248]').replace('!n3Describe(name, len)','!(flags&2 ? n3Describe(name,len) : addEntry(name,0,0))')
        main=code.index('int program(' if cs else 'u8 client(')
        code=code[:code.index('static u8 scan(void)')]+read(out/'list.inc')+code[main:]
        code=code.replace('u16 target;',"""u16 target;
    if (*arg=='@' && strlen(arg)==4) return listOne(arg);""")
        code=code.replace('directory index failed','mount state write failed')
        if cs:
            raw=cc(name,code,'-Os -D ROUTE_TABLE -D RAW_ARGS -C v12/wide.cfg x80/start.s SOURCE x80/lib.c tmp5/crystal.s x80/nexthop.s',0xaf00)
            install(name,image(raw,4,entry=0x7000))
        else:
            net(name,code,'-DSMB' if smb else '')
if multi:
    Path('265bsd-multijob.po').write_bytes(v.data)
    sys.exit(0)
idx=read('net3/index.c')
overlay('netmap',idx[:idx.index('static u16 next')]+'static u8 *node;\n'+read(out/'map.inc'))
if not incremental:
    stage=idx[idx.index('static u8 stage'):]
    stage='static u8 stage(char *path,u16 start) {\n    u16 code=fs->find(path);\n'+stage[stage.index('    u16 j;'):]
    stage=stage.replace('140 + j','start + j').replace('!stage() || !build()', '''!stage(INFO->kind==5 ? DIRSMB : DIRNFS,32) || !stage("/lib/netmap",75) ||
            !stage(INFO->kind==5 ? STATSMB : STATNFS,107) ||
            !stage(INFO->kind==5 ? READSMB : READNFS,140) || !rootNode()''').replace('(u16)band << 8','0x8000')
    for cs in (False,True):
        defs=''.join('#define '+key+' "/lib/'+name+'"\n' for key,name in zip(
            ['DIRSMB','DIRNFS','STATSMB','STATNFS','READSMB','READNFS'],
            ['csmbdir','cnfsdir','csmbstat','cnfsstat','csmbrdr','cnfsrdr'] if cs else ['smbdir','nfsdir','smbstat','nfsstat','smbread','nfsread']))
        code=idx[:idx.index('static u16 next')]+defs+'''
    static u8 rootNode(void) {
        memset(PAGE,0,512);
        U16(PAGE+64)=040555;
        U16(PAGE+66)=2;
        U16(PAGE+74)=65520u;
        PAGE[78]=8;
        return transfer(2,0,PAGE);
    }
    '''+stage
        if cs:
            code=code.replace('#include "../x80/abi.h"', '''#include "lib.h"
    #define fs vol
    #define io(op,b,p) os->block(op,b,p)
    #define text(s) outs(s)''').replace('u8 client(Xapi *os)','int program(int argc,char **argv)')
            install('csindex',image(cc('csindex',code,'-Os -D RAW_ARGS -C x80/x.cfg x80/start.s SOURCE x80/lib.c'),4,entry=0x8000))
        else:
            net('netindex',code)
# The CS receive frame must remain clear of the listing code and data.
for cs in (False,True):
    for proto in ('nfs','smb'):
        smb=proto=='smb'
        name='cs'+proto+'mnt' if cs else proto+'mount'
        code=read('tmp5/'+name+'.c' if cs else 'net3/scan.c')
        if cs:
            code=routed(code)
        pos=code.index('static u8 '+('addEntry' if cs else 'entry')+'(')
        code=code[:pos]+read(out/'jobformat.inc')+code[pos:code.index('{',pos)]+'{ showEntry(name,dir,size); return 1; }'+code[code.index('\n}',pos)+2:]
        code=code.replace('prefix[58]','prefix[248]').replace('!n3Describe(name, len)','!(flags&2 ? n3Describe(name,len) : addEntry(name,0,0))')
        main=code.index('int program(' if cs else 'u8 client(')
        code=code[:code.index('static u8 scan(void)')]+read(out/'list.inc')+code[main:]
        code=code.replace('u16 target;',"""u16 target;
    if (*arg=='@' && strlen(arg)==4) return listOne(arg);""")
        code=code.replace('directory index failed','mount state write failed')
        name=('cs' if cs else '')+proto+'ls'
        code=timestamps(code,cs,smb)
        if cs:
            raw=cc(name,code,'-Os -D ROUTE_TABLE -D RAW_ARGS -C v12/wide.cfg x80/start.s SOURCE x80/lib.c tmp5/crystal.s x80/nexthop.s',0xaf00)
            v.file(lib,name,image(raw,4,entry=0x7000),0o101555)
        else:
            net(name,code,'-DSMB' if smb else '',listing=True)
exec(read(out/'expand.py'))
ls=read('tmp3/ls.c').replace("if(ep->ltype=='d'&&!dflg){","""if(ep->ltype=='d'&&!dflg){
            if ((u16)ep->lnum>16384 && (u16)ep->lnum<32768 && MKIND[MSERIAL(ep->lnum)]>=5) {
                char *q=os->consoleLine;
                u8 mountId=MSERIAL(ep->lnum);
                q[0]='@'; q[1]='A'+mountId; q[2]='A'+LOCALINO(ep->lnum); q[3]='A'+!!aflg+2*!!lflg+4*!!Fflg; q[4]=0;
                os->arguments=q;
                os->command=MKIND[mountId]==5 ?
                    (*os->monitor->slot?"/bin/smbmount":"/bin/cssmbmnt"):
                    (*os->monitor->slot?"/bin/nfsmount":"/bin/csnfsmnt");
                os->monitor->m->refresh=7;
                return 0;
            }""")
ls=ls.replace('signed char aflg','static u8 human;\n#define HUMAN human\n#define EMIT arg_print\n#include "hsize.inc"\nsigned char aflg').replace("case 'l':","case 'h': human=1;continue;\n        case 'l':").replace('4*!!Fflg','4*!!Fflg+8*human').replace('dec80(p->lsize,8);','displaySize(p->lsize,10);')
ls=ls.replace("/bin/cssmbmnt","/lib/cssmbls").replace("/bin/csnfsmnt","/lib/csnfsls").replace("/bin/smbmount","/lib/smbls").replace("/bin/nfsmount","/lib/nfsls")
def av(data):
    data=bytearray(data)
    data[19:22]=b'AV1'
    return bytes(data)
install('ls',av(image(cc('ls',ls,'-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -D ARG_INODES -I tmp3 -C x80/x20.cfg x80/start.s SOURCE lazy/extended.c'),4,entry=0x7000)))
if not incremental:
    install("mkdir",av(image(cc("mkdir",read(out/"makedir.c"),"-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -C x80/x.cfg x80/start.s SOURCE x80/lib.c"),4,entry=0x8000)))
    v.put(v.node(v.entries(10)["mkdir"]),0o101555)
    run('cl65 -t none --cpu 65c02 -o lazy/lookup lazy/lookup.s')
    base=1026*512-0x1000
    def patch(addr,data):
        # The input digest pins all jump targets and the displaced instructions.
        v.data[base+addr:base+addr+len(data)]=data
    patch(0x4fbc,(out/'lookup').read_bytes())
    patch(0x50a7,bytes([0xb0]))
    patch(0x5058,bytes.fromhex('4cc54f'))
    for part in ('linear','guard','open'):
        run(f'cl65 -t none --cpu 65c02 -o lazy/{part} lazy/{part}.s')
    # The obsolete network indirect-block dispatcher is unreachable now.
    # Reject malformed table references and reuse that space for the V7 check.
    run('cl65 -t none --cpu 65c02 -o lazy/sizeguard lazy/sizeguard.s')
    guardcode=(out/'sizeguard').read_bytes()
    assert len(guardcode)==44
    patch(0x4036,guardcode[:25])
    patch(0x6746,bytes([0x67c3-0x6747]))
    patch(0x6757,guardcode[25:])
    patch(0x417c,(out/'linear').read_bytes())
    adapter=(out/'open').read_bytes()
    assert len(adapter)<=115
    start=65237*512+0x14f2
    v.data[start:start+len(adapter)]=adapter
    guard=(out/'guard').read_bytes()
    v.data[65255*512:65255*512+len(guard)]=guard
    exec(read(out/'commands.py'))
    exec(read(out/'traverse.py'))
    exec(read(out/'dfbuild.py'))
    # Keep other READLINE addresses stable, including delete and history.
    run('cl65 -t none --cpu 65c02 -o lazy/overwrite lazy/overwrite.s')
    start=65132*512+0x979c-0x8600
    assert v.data[start:start+5]==bytes.fromhex('c8b180c99b')
    editor=(out/'overwrite').read_bytes()
    assert len(editor)==0x9833-0x979c
    v.data[start:start+len(editor)]=editor
    run('cl65 -t none --cpu 65c02 -o lazy/complete lazy/complete.s')
    completion=(out/'complete').read_bytes()
    for addr,count in [(0x8bf1,0x8cc3-0x8bf1),(0x93a8,4),(0x97d0,17)]:
        start=65132*512+addr-0x8600
        if addr==0x93a8:assert v.data[start:start+4]==bytes.fromhex('a9208002')
        if addr==0x97d0:assert v.data[start:start+count]==bytes([0xea])*count
        v.data[start:start+count]=completion[:count]
        completion=completion[count:]
    assert not completion
    # The old stop string pointed into EXSYS after PROC replaced it.
    # Use the four spare bytes at the end of the resident PROCEX image.
    stop=65238*512+46
    msg=65255*512-4
    assert v.data[stop:stop+4]==bytes.fromhex('a919a2ae')
    assert v.data[msg:msg+4]==bytes(4)
    v.data[stop:stop+4]=bytes.fromhex('a9fca275')
    v.data[msg:msg+4]=b'^Z\n\0'
exec(read(out/'control.py'))
Path('demand.po').write_bytes(v.data)
