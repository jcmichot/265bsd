// Append to service.cjs. Stub nested overlays to test the wrapper and
// verify both stacks for exit, heap, and a pending report with a signal.
const handler=0xa000+hex(proc.match(/^([0-9A-F]+)r.*[.]proc _checked$/m)[1]);
const finish=0xa000+symbol('_finish'),signal=hex(map.match(/^CODE +([0-9A-F]+)/m)[1])+hex(map.match(/process[.]o:[^A-Z]*CODE +Offs=([0-9A-F]+)/)[1])+symbol('_signalTask');
for(const op of [60,70])for(const fault of [-1,0,6]){
    const events=[];
    word(0x80,0x600);
    word(0x1fe,0x6ff);
    mem[labels['._pid']]=3;
    mem[0x9f02]=op;
    mem[0x9f04]=42;
    mem[0xe0f3]=fault<0?0:1;
    cpu.setState({...cpu.getState(),pc:handler,sp:253});
    let budget=500;
    while(cpu.getPC()!==0x700 && --budget){
        const s=cpu.getState();
        let a;
        if(s.pc===labels['._memoryGate']){events.push('heap');a=23;}
        else if(s.pc===labels['._faultReport']){events.push('report');a=fault;}
        else if(s.pc===finish || s.pc===signal){
            events.push(s.pc===finish?'finish':'signal');
            assert.equal(mem[read(128)],3);
            assert.equal(s.a,s.pc===finish?42:6);
            word(128,read(128)+1);
            a=17;
        }else{cpu.step();continue;}
        cpu.setState({...s,pc:read(257+s.sp)+1,sp:s.sp+2,a});
    }
    assert.ok(budget);
    const expected=[];
    if(op===70)expected.push('heap');
    if(fault>=0)expected.push('report');
    if(fault>0)expected.push('signal');
    else if(op===60)expected.push('finish');
    assert.deepEqual(events,expected);
    assert.equal(cpu.getState().a,fault>0?17:op===70?23:0);
    assert.equal(mem[0xe0f3],0);
    assert.equal(read(128),0x600);
    assert.equal(cpu.getState().sp,255);
}
console.log('PASS 6 PROC wrapper cases with nested calls stubbed');
