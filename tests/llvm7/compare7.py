"""Relever les tailles et les temps de commande du banc réseau."""
from pathlib import Path
import csv,re
root=Path(__file__).parent
def segments(path):
    rows=re.findall(r'^([A-Z0-9_]+) +[0-9A-F]{6} +[0-9A-F]{6} +([0-9A-F]{6}) +[0-9]+',path.read_text(),re.M)
    return {name:int(value,16) for name,value in rows}
def results(path):
    lines=path.read_text()
    assert 'PASS FTP and HTTP' in lines
    return {name:int(value) for name,value in re.findall(r'^RESULT (.*) (\d+)$',lines,re.M)}
with (root/'sizes.csv').open('w') as f:
    out=csv.writer(f)
    out.writerow(['segment','WIP6','WIP7','delta'])
    a,b=segments(root/'kernel.map'),segments(root/'artifacts/kernel.map')
    out.writerow(['kernel_file',22420, (root/'artifacts/kernel').stat().st_size,(root/'artifacts/kernel').stat().st_size-22420])
    for k in sorted(a.keys()&b.keys()):
        out.writerow([k,a[k],b[k],b[k]-a[k]])
with (root/'network.csv').open('w') as f:
    out=csv.writer(f)
    out.writerow(['KiB','commande','WIP6_us','WIP7_us','variation_pct'])
    for banks in (1,31):
        a,b=[results(root/f'{prefix}guest{banks}.log') for prefix in ('old','')]
        assert a.keys()==b.keys()
        for k in a:
            out.writerow([(banks+1)*64,k,a[k],b[k],round(100*(b[k]-a[k])/a[k],2)])
from statistics import median
def series(text,kind):
    if kind in ('save','restore'):
        op=2 if kind=='save' else 1
        assert text.count('=> IOPASS')==5
        return [int(x) for x in re.findall(r'^SWAP \d+ '+str(op)+r' 0 (\d+)$',text,re.M)]
    op=3 if kind=='read72' else 4
    assert '=> BULKPASS' in text
    values=re.findall(r'^BLOCK 1 '+str(op)+r' \d+ (\d+)$',text,re.M)
    assert len(values)==576
    return [sum(map(int,values))]
with (root/'context.csv').open('w') as f:
    out=csv.writer(f)
    out.writerow(['KiB','operation','samples','WIP6_us','WIP7_us','variation_pct'])
    for b in [1,31]:
        for kind in ['save','restore','read72','write72']:
            prefixes=('context6-','io-mos-') if kind in ('save','restore') else ('deep6-','deep')
            old,new=[series((root/f'{prefix}{b}.log').read_text(),kind) for prefix in prefixes]
            assert len(old)==len(new)>0
            x,y=median(old),median(new)
            out.writerow([(b+1)*64,kind,len(old),x,y,round(100*(y-x)/x,2)])
