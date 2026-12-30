"""Combine complete command measurements and check the number of transfers."""
import csv
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parent.parent
base = Path(sys.argv[1]) if len(sys.argv)>1 else root/'tests/release39/network'
rows = []
for name in ['base','direct','mounted','mounted2m','large','smb256','nfs256']:
    version='0.27.38' if name=='base' else '0.27.39'
    ram=2048 if name.endswith('2m') else 128
    samples=0
    with (base/(name+'.csv')).open() as source:
        for row in csv.DictReader(source):
            if not row['size']:
                continue
            if name in ('smb256','nfs256'):
                row['state']='cold'
                row['proto']=name[:3]
            method={'get':'direct','cold':'V7-froid','warm':'V7-cache'}[row['state']]
            proto=row['proto']
            key=dict(nfs='NFS6',smb='SMB8',ftp='RETR')[proto]
            requests=json.loads(row['counts']).get(key,0)
            if (requests==0)!=(method=='V7-cache'):
                raise ValueError(f"{name} unexpectedly made {requests} requests for {row['cmd']}")
            rows.append([version,ram,name,proto,method,row['size'],row['cycles'],
                         row['KiBps_1MHz'],requests,row['cmd']])
            samples+=1
    expected={'base':4,'direct':4,'mounted':14,'mounted2m':14,'large':3,'smb256':1,'nfs256':1}
    if samples!=expected[name]:
        raise ValueError(f'{name} has {samples} verified samples, expected {expected[name]}')

result=base/'SMBXFS-NFS-FTP-02739.csv'
with result.open('w',newline='') as stream:
    writer=csv.writer(stream)
    writer.writerow(['image','RAM_Kio','serie','protocole','operation','octets','cycles',
                     'Kio_s_1MHz','requetes_donnees','commande'])
    writer.writerows(rows)
print(result, len(rows), 'verified transfers')
