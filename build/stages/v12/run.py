"""MMIO benchmark on an in-memory copy of a 2.65BSD image."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import random
import shutil
import socket
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent
BASE = ROOT.parent
sys.path.insert(0, str(BASE / 'tools'))
from installbin import Volume


def harness():
    cpu = (BASE / 'tests/test-apple2js.cjs').read_text()
    chip = (BASE / 'tests/net-w5100.cjs').read_text()
    if os.getenv("ODD"):
        # Split SMB prefix on the first receive. Limit subsequent TCP chunks.
        chip=chip.replace("Math.min(rx[i].length,2048)",
            "Math.min(rx[i].length,chip[s]===2?2048:(data && chip.readUInt16BE(s+16)===445?2:317))")
    # For mixed GET/PUT controls only, a RETR has already consumed 226.
    if os.getenv('ALLOW_PUT'):
        chip=chip.replace('const i=(s-1024)>>8;\n    if(v===16)',
            'const i=(s-1024)>>8;\n    if(v===8 && i===1)relaySocket(s,"finish");\n    if(v===16)')
    bridge = (ROOT / 'bridge.js').read_text()
    if os.getenv('MIXED_FTP'):
        chip=chip.replace('v===8 && i===1','v===8 && i===1 && chip[s+3]!==28')
    probe = (ROOT / 'probe.js').read_text()
    if os.getenv("PROFILE8"):
        bridge += (ROOT / 'aux.js').read_text()
        bridge = bridge.replace('if(!p)return;', 'if(!p)return; observe(p,pc,now);')
        probe = probe.replace('await until(cmd,', 'if(profile)profile.begin=begin; await until(cmd,')
        probe = probe.replace('const line=screen();', """if(profile){
            const {entry8000,entry7000,auxCalls,auxCycles}=profile;
            console.log("AUX8",JSON.stringify({cmd,entry8000,entry7000,auxCalls,auxCycles,cycles}));
        }
        const line=screen();""")
    chip = chip[:chip.index('function udp')]+bridge+chip[chip.index('function command'):]
    chip = chip.replace("if(chip.readUInt16BE(s+16)===21)supply(s,'220 Ready\\r\\n');",
                        "relaySocket(s,'connect');")
    assert "relaySocket(s,'connect');" in chip
    cpu = cpu.replace("function step(){","function step(){sample(cpu.getPC(),cpu.getCycles());")
    cpu = cpu.replace('    const io={', chip+'\n    const io={')
    cpu = cpu.replace('ioSwitch(o,v) {', 'ioSwitch(o,v) { if(o>=164&&o<=167)return w5100(o,v);')
    if os.getenv('CRYSTAL'):
        cpu=(BASE/'tests/test-apple2js.cjs').read_text()
        cpu=cpu.replace("function step(){","function step(){sample(cpu.getPC(),cpu.getCycles());")
        start=cpu.index("    const cs=quick===")
        end=cpu.index("    let active=false",start)
        crystal=(ROOT/'cs8900.cjs').read_text()
        crystal=crystal[crystal.index('function sum'):crystal.index('module.exports')]
        relay=bridge[bridge.index('const peers'):bridge.index('function relaySocket')]
        relay+='function relay(port,operation,packet=Buffer.alloc(0)){\n'
        relay+=bridge[bridge.index('    const query'):bridge.index('    let [reply,body]')]
        relay+='return JSON.parse(response).map(hex=>Buffer.from(hex,"hex"));}\n'
        hooks=bridge[bridge.index('let profile=null;'):]
        cs=crystal+'\nconst cs=new Crystal();\n'+relay+(ROOT/'ether.js').read_text()+hooks
        if os.getenv("LANCE"):
            cs=cs.replace("const cs=new Crystal();",(ROOT/"lance.js").read_text()+"\nconst cs=new Lance();")
        cpu=cpu[:start]+cs+cpu[end:]
        probe=probe.replace("ifconfig 10.0.0.8 255.255.255.0 10.0.0.1','W5100 SLOT 2",
                            "ifconfig 127.0.0.8','cs0 CS8900A slot 5 inet 127.0.0.8")
        if os.getenv("LANCE"):
            probe=probe.replace("cs0 CS8900A","lg0 LANceGS")
    return cpu.replace("    else await until('','Cards: last scan');",probe,1)


def plans(args, sizes):
    def command(cmd, expect=None, **kw):
        return dict(cmd=cmd, expect=expect, **kw)
    if args.plan:
        return json.loads(args.plan.read_text())
    plan = []
    if args.mode!='baseline':
        for fs in ('smb','nfs'):
            plan.append(command('mkdir /'+fs))
        plan += [
            command('mount -t smbxfs -o ro,guest //127.0.0.1/public /smb'),
            command('mount -t nfs -o ro 127.0.0.1:20048@export /nfs'),
            command('mount','smbxfs'),
            command('df','/nfs'),
            command('smbprobe 127.0.0.1 public','SHARE OK'),
            command('smb ls 127.0.0.1 public','f16'),
            command('smb cat 127.0.0.1 public sub/hello','NESTED OK'),
            command('nfs 127.0.0.1 20048 @export','NFS /net RO'),
        ]
        for fs in ('smb','nfs'):
            plan += [
                command(f'ls /{fs}', 'f16'),
                command(f'cat /{fs}/note', 'WIP3 NOTE'),
                command(f'cd /{fs}/sub'),
                command('pwd', f'/{fs}/sub'),
                command('cat hello', 'NESTED OK'),
                command('cd /'),
            ]
    else:
        plan += [
            command('nfs 127.0.0.1 20048 @export','NFS /net RO'),
            command('ls /net','f16'),
            command('cat /net/note','WIP3 NOTE'),
        ]
    for k in sizes:
        if args.mode!='baseline':
            plan.append(command(f'smb get 127.0.0.1 public f{k} /sget{k}', 'SMB GET OK',
                                proto='smb',state='get',target=f'sget{k}',file=f'f{k}'))
            plan.append(command(f'nfs get /net/f{k} /nget{k}', 'NFS GET OK',
                                proto='nfs',state='get',target=f'nget{k}',file=f'f{k}'))
            for fs in ('smb','nfs'):
                for suffix, state in [('a','cold'),('b','warm')]:
                    target = f'{fs}{k}{suffix}'
                    plan.append(command(f'cp /{fs}/f{k} /{target}', proto=fs, state=state,
                                        target=target, file=f'f{k}'))
        else:
            plan.append(command(f'nfs get /net/f{k} /n{k}', 'NFS GET OK', proto='nfs',
                                state='get',target=f'n{k}',file=f'f{k}'))
        plan.append(command(f'wget -O ftp{k} ftp://127.0.0.1/f{k}', 'SESSION OK',proto='ftp',
                            state='get',target=f'ftp{k}',file=f'f{k}'))
    if args.mode!='baseline':
        plan.append(command('nfs umount','NFS OFF'))
        for fs in ('smb','nfs'):
            plan += [command('umount /'+fs,'unmounted'),command('ls /'+fs,absent='f16')]
    else:
        plan += [command('nfs umount','NFS OFF')]
    if not args.quick:
        plan.append(command('fsck','FSCK OK'))
    return plan


def ports():
    with socket.socket(type=socket.SOCK_DGRAM) as a, socket.socket(type=socket.SOCK_DGRAM) as b:
        a.bind(('127.0.0.1',0))
        b.bind(('127.0.0.1',0))
        return str(a.getsockname()[1]),str(b.getsockname()[1])


def verify(tmp, pub, args):
    disk=Volume(bytearray((tmp/'post.po').read_bytes()))
    records=json.loads((tmp/'records.json').read_text())
    for item in records:
        if 'target' not in item:
            continue
        target=item['target']
        file=(pub/item['file']).read_bytes()
        if 'upload' in item:
            assert (pub/item['upload']).read_bytes()==file, 'FTP STOR mismatch'
        if 'offset' in item:
            file=file[item['offset']:item['offset']+item['length']]
        actual=disk.bytes(disk.entries(2)[target])
        if file!=actual:
            raise ValueError(f'{target} mismatch, expected {len(file)} bytes, got {len(actual)} bytes')
        item['size']=len(file)
        item['KiBps_1MHz']=round(1e6*len(file)/1024/item['cycles'],4)
        print('VERIFIED',target,len(file),item['KiBps_1MHz'],'KiB/s @ 1MHz',flush=True)
    if args.csv:
        columns=['cmd','proto','state','size','cycles','KiBps_1MHz','counts','v7','network','calls','reads','writes','superWrites','commits']
        with args.csv.open('w',newline='') as f:
            writer=csv.DictWriter(f, fieldnames=columns, extrasaction='ignore')
            writer.writeheader()
            for item in records:
                writer.writerow(dict(item,counts=json.dumps(item['counts'],sort_keys=True)))
    if args.disk:
        shutil.copyfile(tmp/'post.po',args.disk)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image',type=Path)
    parser.add_argument('--deps',type=Path,default=Path(os.environ.get('DEPS',BASE.parent/'deps')))
    parser.add_argument('--mode',choices=['baseline','mounted','wip'],default='mounted')
    parser.add_argument('--release',choices=['0.27.38','0.27.39','0.27.40','0.27.41'],default='0.27.39')
    parser.add_argument('--banks',type=int,choices=[1,7,15,31,63],default=1,
                        help='1 auxiliary bank for 128 KiB, 31 for 2 MiB')
    parser.add_argument('--large',action='store_true',
                        help='also export 48 directory entries and a 256 KiB binary')
    parser.add_argument('--quick',action='store_true',help='16 KiB, skip fsck')
    parser.add_argument('--plan',type=Path,help='JSON array of cmd, expect and optional target/file')
    parser.add_argument('--disk',type=Path)
    parser.add_argument('--csv',type=Path)
    parser.add_argument('--unfsd',default=os.getenv('UNFSD') or shutil.which('unfsd') or 'unfsd')
    args=parser.parse_args()
    print('Disk SHA256',hashlib.sha256(args.image.read_bytes()).hexdigest(),flush=True)
    sizes=[16] if args.quick else [16,32]
    plan=plans(args,sizes)
    with tempfile.TemporaryDirectory(prefix='v') as work:
        tmp=Path(work)
        (tmp/'deps').symlink_to(args.deps.resolve())
        (tmp/'boot.cjs').write_text(harness())
        pub=tmp/'pub'
        pub.mkdir()
        (pub/'sub').mkdir()
        (pub/'note').write_text('WIP3 NOTE\n')
        (pub/'sub'/'hello').write_text('NESTED OK\n')
        for k in (16,32):
            (pub/f'f{k}').write_bytes(random.Random(k).randbytes(4103 if os.getenv("ODD") else 1024*k))
        if args.plan and args.plan.stem=='overwrite':
            src=(pub/'f32').read_bytes()
            dst=bytearray((pub/'f16').read_bytes())
            dst[9*513:14*513]=src[2*513:7*513]
            (pub/'patched').write_bytes(dst)
            dst[7*2048:]=src[2048:4*2048]
            (pub/'extended').write_bytes(dst)
        if args.plan and args.plan.stem in ('window','direct','longcs','profile','band'):
            (pub/'big').write_bytes(random.Random(73).randbytes(int(os.getenv('BAND_BYTES','73735'))))
        if args.plan and args.plan.stem=="double":
            (pub/"big").write_bytes(random.Random(73).randbytes(145415))
        if args.large:
            for j in range(48):
                (pub/f'small{j:02}').write_text(f'Entry {j} here.\n')
            (pub/'f256').write_bytes(random.Random(256).randbytes(256*1024))
        conf=tmp/'exports'
        conf.write_text(f'{pub} 127.0.0.1(ro,insecure)\n')
        nfs,mount=ports()
        server=subprocess.Popen([args.unfsd,'-d','-p','-s','-l','127.0.0.1','-n',nfs,'-m',mount,'-e',str(conf)],cwd=tmp)
        try:
            time.sleep(.2)
            if server.poll() is not None:
                raise RuntimeError('unfsd startup failed')
            env=dict(os.environ,BANKS=str(args.banks),RELEASE=args.release,
                     NFS_PORT=nfs,MOUNT_PORT=mount,EXPORT=str(pub),
                     TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(args.image.resolve()),
                     PYTHON=sys.executable,PEERS=str(ROOT/'peers.py'),PLAN=json.dumps(plan),
                     PYTHONPATH=os.pathsep.join([str(BASE/"banc/.deps"),os.getenv('PYTHONPATH','')]))
            if os.getenv('LOCAL_COPY'):
                # Same local input, independent of any previous download.
                buf=bytearray(args.image.read_bytes())
                # Optional control on a disposable WIP7 copy, matching WIP12 free space.
                if os.getenv('ALIGN9'):
                    Volume(buf).file(10,'control9',bytes(31*512),0o100644)
                    assert Volume(buf).word(518)==24 and Volume(buf).word(932)==41423
                source='big' if args.plan.stem=='double' else 'f32'
                Volume(buf).file(2,'nf',(pub/source).read_bytes(),0o100644)
                (tmp/'input.po').write_bytes(buf)
                env['IMAGE']=str(tmp/'input.po')
            subprocess.run(['node','boot.cjs' ,'--console'],cwd=tmp,check=True,env=env,timeout=900)
            verify(tmp,pub,args)
        finally:
            server.terminate()
            server.wait()


if __name__=='__main__':
    main()
