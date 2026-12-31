"""Generate call-site probes from cc65 labels for this build only."""
from pathlib import Path
import re
names={'stage','chunk','exchange','n3RPC','take','sendData','recvbuf','sendbuf','transfer','remoteReadRange','report','readInput'}
print('local sites={')
for file in ('nfsread','smbread','cnfsrdr','csmbrdr','bulkdd'):
    labels=Path('lazy/'+file+'.lbl').read_text()
    raw=Path('lazy/'+file).read_bytes()
    base=0x7000 if file=='bulkdd' else 0x8000
    for target,name in sorted(set(re.findall(r'al ([0-9A-F]+) \._(\w+)',labels))):
        if name not in names:continue
        op=b'\x20'+int(target,16).to_bytes(2,'little')
        for pc in range(len(raw)-2):
            if raw[pc:pc+3]==op:
                print('{%d,%d,"%s","%s"},'%(base+pc,int(target,16),file,name))
print('}')
