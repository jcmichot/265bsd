"""Report only matching guest results, including generated C files."""
from pathlib import Path
from statistics import median
import csv, json
root=Path(__file__).parent
expected={'cksum':'250848256 4096 sample','sum':'44185     8','wc':'512 1024 4096','strings':'BINARY TEST','lex':'','yacc':''}
files={}
with (root/'Utilitaires-LLVM-WIP10.csv').open('w') as stream:
    out=csv.writer(stream)
    out.writerow('KiB programme cc65_octets LLVM_octets cc65_us LLVM_us gain_pct acceleration'.split())
    for b in (1,31):
        sizes={}
        times={}
        for compiler in ('cc','llvm'):
            for r in (1,2,3):
                generated={}
                for line in (root/f'{compiler}-{b}-{r}.log').read_text().splitlines():
                    if line.startswith('SIZE '):
                        _,name,size=line.split()
                        sizes[compiler,name]=int(size)
                    if line.startswith('MEASURE '):
                        _,name,t,reply=line.split(' ',3)
                        assert json.loads(reply).removesuffix('# _').rstrip()==expected[name],line
                        times.setdefault((compiler,name),[]).append(int(t))
                    if line.startswith('FILE '):
                        _,name,size,digest=line.split()
                        generated[name]=(size,digest)
                assert len(generated)==2
                if not files:files=generated
                assert generated==files
        for n in expected:
            assert all(len(times[c,n])==3 for c in ('cc','llvm'))
            a,z=[median(times[c,n]) for c in ('cc','llvm')]
            out.writerow([(b+1)*64,n,sizes['cc',n],sizes['llvm',n],a,z,round(100*(a-z)/a,2),round(a/z,3)])
