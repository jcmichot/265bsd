"""Instrument SmartPort writes during each data BRK of the WIP9 probe."""
from pathlib import Path
src=Path('../tests/llvm7/bulk.py').read_text()
src=src.replace('let watch=false','let writes=0,watch=false').replace('site=pc;start=', 'site=pc;writes=0;start=')
src=src.replace('n,elapsed);','n,elapsed,writes);')
src=src.replace('    for(trial=1;', '''    const originalWrite=sp.writeBlock.bind(sp);
    sp.writeBlock=(...args)=>{
        if(site && sites[site][0]===4)writes++;
        return originalWrite(...args);
    };
    for(trial=1;''')
exec(compile(src,'bulk.py','exec'))
