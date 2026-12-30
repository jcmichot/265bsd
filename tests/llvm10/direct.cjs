// Append to tests/llvm7/bounds.cjs to reuse the linked V7 test harness.
// The allocation path can defer only the initial write of a direct block.
const nodeAddress=hex(map.match(/^TASKDATA +([\dA-F]+)/m)[1])+
    hex(map.match(/v7\.o:[\s\S]*?TASKDATA +Offs=([\dA-F]+)/)[1])+
    address('_hotNode:')-base;
const allocate10=address('allocate5:');
for(const kind of ['direct','indirect','temporary','secondary','other','partial']){
    const node=kind==='other'?0x6000:nodeAddress;
    mem[labels['._second']]=kind==='secondary'?128:0;
    mem[nodeAddress+51]=kind==='temporary'?1:0;
    word(variable('node5'),node);
    mem[variable('depth')]=kind==='indirect'?1:0;
    mem[variable('pos5')]=14;
    word(variable('done5'),kind==='partial'?512:0);
    word(superblock+6,2);
    word(superblock+14,4096);
    word(superblock+420,256);
    word(node+14,0);
    mem.fill(0xa5,cache,cache+512);
    events.length=0;
    invoke(allocate10,0);
    assert.equal(read(node+14),4096,kind);
    assert.equal(read(cached),4096);
    assert.ok(mem.slice(cache,cache+512).every(x=>x===0));
    assert.deepEqual(events,kind==='direct'?['super']:['super','w4096'],kind);
}
console.log('PASS direct initialization and five fallback cases');
