"""Overwrite one 128-byte range repeatedly, then close, reopen and verify."""
from pathlib import Path
src=Path('../tests/llvm7/bulk.py').read_text()
a=src.index('for chunk in range(48):')
b=src.index("for c in b'BULKPASS")
src=src[:a]+'''for chunk in range(17):
    if chunk:
        for i in range(4):store(128+i,0)
        call(19,3,0)
    code.extend([0xa2,127,0x8a,0x49,chunk,0x9d,128,159,0xca,0x10,0xf7])
    store(5,128)
    call(4,3,128,chunk)
call(6,3,0)
call(5,0,3)
store(5,128)
call(3,3,128,16)
call(6,3,0)
call(62,0,0)
'''+src[b:]
src=src.replace('let watch=false','let writes=0,watch=false').replace('site=pc;start=', 'site=pc;writes=0;start=')
src=src.replace('n,elapsed);','n,elapsed,writes);')
src=src.replace('    for(trial=1;', '''    const originalWrite=sp.writeBlock.bind(sp);
    sp.writeBlock=(...args)=>{
        if(site && sites[site][0]===4)writes++;
        return originalWrite(...args);
    };
    for(trial=1;''')
exec(compile(src,'rewrite-bulk.py','exec'))
