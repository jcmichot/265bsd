// Append to the shared CPU fixture (first 35 lines of cache7.cjs).
function invoke(name,ax,words){
    word(128,0x600);
    words.forEach((v,i)=>word(0x600+2*i,v));
    word(0x1fe,0x6ff);
    cpu.setState({...cpu.getState(),pc:labels['.'+name],sp:253,a:ax&255,x:ax>>8});
    let ticks=10000;
    while(cpu.getPC()!==0x700&&--ticks)cpu.step();
    assert(ticks);
    assert.equal(read(128),0x600+words.length*2);
    return cpu.getState().a;
}
for(let n=0;n<65536;n++){
    invoke('decimal12',10,[0x3fe,n]);
    const text=Buffer.from(n+'\0');
    assert.deepEqual(mem.slice(0x3fe,0x3fe+text.length),new Uint8Array(text));
}
for(const sign of ['','-','+','  -','\t']){
    for(const n of [0,1,9,10,99,128,255,256,12345,65535]){
        mem.set(Buffer.from(sign+n+'X\0'),0x3fe);
        assert.equal(invoke('parse12',0x3fe,[]),(sign.includes('-')?-n:n)&255);
    }
}
for(let n=0;n<=32;n++){
    const s='x'.repeat(n);
    mem.set(Buffer.from(s+'\0'),0x3fe);
    mem.fill(255,0x4fe,0x530);
    invoke('name12',11,[0x3fe,0x4fe]);
    assert.deepEqual([...mem.slice(0x4fe,0x509)],[...Buffer.from(s.slice(0,11).padEnd(11,'\0'))]);
    assert.equal(mem[0x509],255);
    mem.set(Buffer.from('dir/\0'),0x4fe);
    invoke('append12',14,[0x3fe,0x4fe]);
    const expected=Buffer.from('dir/'+s.slice(0,14)+'\0');
    assert.deepEqual([...mem.slice(0x4fe,0x4fe+expected.length)],[...expected]);
}
console.log('PASS 65536 decimal values, 50 signed parses and 66 bounded copies');
