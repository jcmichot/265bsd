"""Measure non-overlapping CPU regions and transitions during the second echo."""
import json,re,sys
from pathlib import Path
folder=Path(sys.argv[3])/'banks'
report=(folder/'aux.map').read_text()
labels=dict(re.findall(r'\b(G\d+)\s+([A-F0-9]{6}) RLA',report))
entries={}
for unit,name,page,label in json.loads((folder/'functions.json').read_text()):
    entries[(43+page//22)*65536+int(labels[label],16)]=unit+' '+name
src=Path('tests/gnu-bench.py').read_text()
a=src.index('    for(const [cmd')
b=src.index("    await until('fsck'",a)
src=src[:a]+r"""
    activeProbe=true;
    keys.push(...Buffer.from('/bin/bash-2.05b -i\recho\recho\recho\rexit\recho END\r'));
    await until('','END');
"""+src[b:]
def address(symbol):
    return int(re.search(r'\b'+symbol+r'\s+([A-F0-9]{6}) RLA',report)[1],16)
alloc = [address(k) for k in ('_malloc','_realloc','_free')]
# Linker offsets within CODE, excluding banked library objects.
base=int(re.search(r'^CODE +([0-9A-F]+)',report,re.M)[1],16)
regions=[]
for mod,start,size in re.findall(r'resident\.lib\(([^)]+)\):\s+CODE +Offs=([0-9A-F]+) +Size=([0-9A-F]+)',report):
    first=base+int(start,16)
    regions.append([first,first+int(size,16), 'strings' if mod.startswith(('mem','str')) else 'runtime'])
nearEnd=int(re.search(r'^NEAR +[0-9A-F]+ +([0-9A-F]+)',report,re.M)[1],16)
inject=r"""
    // 0x88 = resume minus mp_call in the ca65 listing of calls.s.
    const resumePC=CALLBASE+0x88;
    let entrySP=-1,frames=[],timings=[];
    const lib=[];
    for(const [a,b,n] of REGIONS)for(let i=a;i<b;i++)lib[i]=n;
    let marks=[],begin=0;
    const alloc=ALLOCATORS;
    let endAlloc=-1,previous="other";
    let activeProbe=false,k=0,phase='',last='',calls={},edges={},cost={},prev=0;
    const entries=ENTRIES;
    function nextPhase(name){
        if(phase)console.log(JSON.stringify({phase,cost,marks,calls,edges,timings}));
        frames=[];timings=[];calls={};edges={};cost={};marks=[];begin=cpu.getCycles();phase=name;last='';prev=cpu.getCycles();
    }
""".replace('CALLBASE',str(address('mp_call'))).replace('ENTRIES',json.dumps(entries)).replace('ALLOCATORS',json.dumps(alloc)).replace('REGIONS',json.dumps(regions)).replace('NEAREND',str(nearEnd))
step=r"""
    if(phase){
        const p=cpu.getPC(),now=cpu.getCycles();
        const code=bank>=43&&bank<63;
        const n=code&&entries[bank*65536+p];
        // The guest stack is still selected before start_code. Only
        // close the frame after RTS has consumed its two return bytes.
        if (p===0x9b0f && bank && !code) entrySP=cpu.getState().sp;
        if (p===resumePC && bank && !code && frames.length){
            let t=frames.at(-1);
            if(cpu.getState().sp===((t.sp+2)&255)){
                timings.push([t.name,t.start,now-begin-t.start]);
                frames.pop();
            }
        }
        if(n){
            if(/ _(rl_set_signals|rl_clear_signals|rl_initialize|rl_set_prompt|prompt_again|rl_prep_terminal|rl_deprep_terminal|rl_redisplay|rl_reset_line_state|rl_expand_prompt|set_signal_handler|block_sigint|release_sigint)$/.test(n)){
                frames.push({name:n,start:now-begin,sp:entrySP});
            }
            if(/ _(read_token|execute_command|echo_builtin|prompt_again|rl_read_key|rl_insert_text)$/.test(n))
                marks.push([n,now-begin]);
            calls[n]=(calls[n]||0)+1;
            if(last&&n!==last){const key=last+'|'+n;edges[key]=(edges[key]||0)+1;}
            last=n;
        }
        // Each allocator has a seven-byte MP1 gate before the RTS.
        if(!code && bank && alloc.includes(p) && endAlloc<0)endAlloc=p+7;
        if(!code && bank && p===endAlloc)endAlloc=-1;
        const region=endAlloc>=0?'allocator':p>=0x9b00&&p<0x9d00?'direct':code?'paged':
          bank&&bank===main.read(154,240)&&p>=512&&p<=NEAREND?'near':bank&&lib[p]?lib[p]:bank&&p>=0x8069&&p<0x81f3?'gate':
          p>=0x9000&&p<0x9800?'window':p>=0x8000&&p<0x9000?'resident':'other';
        cost[previous]=(cost[previous]||0)+now-prev;previous=region;
        prev=now;
    }
    cpu.step();
"""
step=step.replace('NEAREND',str(nearEnd))
src=src.replace('mark="await','''src=src.replace('function step(){',inject+'function step(){').replace('                cpu.step();',step)
src=src.replace('keys.shift(); reads=0;',"""if(activeProbe && keys.length){
    if(k===24)nextPhase('input');
    if(k===28)nextPhase('command');
    if(k===29)nextPhase('');
    k++;
} keys.shift(); reads=0;""")
mark="await''')
exec(src)
