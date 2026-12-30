from pathlib import Path
import json,sys
sys.path.insert(0,'tools')
from installbin import binaries
programs=dict(binaries(Path(sys.argv[1]).read_bytes()))
jobs=[dict(cmd='nfs 127.0.0.1 20048 @export',expect='NFS /net RO')]
for proto,cmd in [('nfs','nfs get /net/f32 /nf'),('smb','smb get 127.0.0.1 public f32 /sm'),('ftp','ftp 127.0.0.1 get f32 ft'),('wget','wget -O wg http://127.0.0.1/f32'),('wf','wget -O wf ftp://127.0.0.1/f32')]:
    raw=programs['wget' if proto=='wf' else proto][16:]
    addr=32768+raw.index(bytes.fromhex('a0148002a018'))
    jobs.append(dict(cmd=cmd,proto=proto,target=proto[:2],file='f32',burst=addr))
for proto,cmd in [("cp","cp /nf /copy"),("dd512","dd if=/nf of=/d512 bs=512"),("dd1024","dd if=/nf of=/d1024 bs=1024"),("dd2048","dd if=/nf of=/d2048 bs=2048")]:
    jobs.append(dict(cmd=cmd,proto=proto,target={"cp":"copy","dd512":"d512","dd2048":"d2048","dd1024":"d1024"}[proto],file="f32"))
if 'WIP12' in sys.argv[1] or '02740' in sys.argv[1]:
    jobs.append(dict(cmd='dd if=/nf of=/d4096 bs=4096',proto='dd4096',target='d4096',file='f32'))
jobs.extend([dict(cmd='nfs umount'),dict(cmd='fsck',expect='FSCK OK')])
print(json.dumps(jobs))
