"""Pack byacc's V7 grammar tables for a 16-bit LR driver."""
from pathlib import Path
import re,struct
c=Path("y.tab.c").read_text()
assert 'YYTABLESIZE 1978' in c and 'YYFINAL 1' in c
out=Path('grammar.h').open('w')
data=bytearray()
for name in 'lhs len defred dgoto sindex rindex gindex table check'.split():
    values=list(map(int,re.findall(r'-?\d+',c.split('yy'+name+'[] = {')[1].split('};')[0])))
    if name=='lhs':values[0]=0  # production zero is never reduced
    if name in ('table','check'):
        data.extend(struct.pack('<'+'h'*len(values),*values))
    else:
        print('static '+('u8' if name in ('lhs','len','defred') else 'int')+' yy'+name+'[]={',file=out)
        for i in range(0,len(values),16):print(','.join(map(str,values[i:i+16]))+',',file=out)
        print('};',file=out)
Path('pcc.tbl').write_bytes(data)
