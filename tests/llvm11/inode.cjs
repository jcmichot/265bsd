// Append to the V7 bounds harness. Start after stamp; stop before disk I/O.
const compare=address('same11:');
const success=address('bridgeBB1_8:',compare);
const td=hex(map.match(/^TASKDATA +([\dA-F]+)/m)[1])+
    hex(map.match(/v7\.o:[\s\S]*?TASKDATA +Offs=([\dA-F]+)/)[1]);
const join=td+address('_joinSector:')-base;
for(const joined of [0,1])for(let n=-1;n<64;n++){
    mem[join]=joined;
    mem.fill(0x55,0x8000,0x8040);
    mem.fill(0x55,0x8100,0x8140);
    if(n>=0)mem[0x8000+n]=0xa1;
    word(labels['.ptr1'],0x8000);
    word(labels['.ptr2'],0x8100);
    cpu.setState({...cpu.getState(),pc:compare,y:63,sp:253});
    let budget=1000;
    while(cpu.getPC()!==success && cpu.getPC()!==wr && --budget)cpu.step();
    assert.ok(budget);
    assert.equal(cpu.getPC(),joined||n<0?success:wr);
    assert.deepEqual(mem.slice(0x8000,0x8040),mem.slice(0x8100,0x8140));
}
console.log('PASS 130 inode comparisons, all offsets and joined sectors');
for(const ino of [0,1,257,8192])for(const second of [0,128])for(const bypass of [0,1]){
    word(labels['._hotIno'],ino);
    mem[labels['._second']]=second;
    mem[labels['._noCache']]=bypass;
    word(0x1fe,0x6ff);
    cpu.setState({...cpu.getState(),pc:labels['.sizeAddress11'],a:1,x:1,sp:253});
    const hit=ino===257&&!second&&!bypass;
    const target=hit?0x700:labels['._inodeAddress'];
    for(let i=0;i<32 && cpu.getPC()!==target;i++)cpu.step();
    assert.equal(cpu.getPC(),target);
    assert.equal(cpu.getState().a+256*cpu.getState().x,hit?nodeAddress:257);
}
console.log('PASS 16 root and bypass size cases');
