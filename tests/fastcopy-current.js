// Optional Apple2js accelerator for the two-page RAMWorks copy loop.
// Only after RAMRD/RAMWRT was selected, while IRQs are masked. Execute
// the soft-switch restoration and RTS in the CPU as usual. This shortcut
// is for compiler diagnostics, not timing or IRQ tests.
if(cpu.getPC()===0xd047 && cpu.read(0xd047)===0xb1 && cpu.read(0xd048)===0x70 &&
   cpu.read(0xd078)===0x9c && cpu.read(0xd079)===2){
    const state=cpu.getState();
    const src=cpu.read(0x70)+256*cpu.read(0x71);
    const dst=cpu.read(0x72)+256*cpu.read(0x73);
    if(state.x===2 && !state.y && (state.s&4) &&
       src>=0x800 && dst>=0x800 && src<=0xbe00 && dst<=0xbe00){
        const readAux=cpu.read(0x74)===1;
        const from=readAux?banks[bank].mem:main.mem;
        const to=readAux?main.mem:banks[bank].mem;
        to.set(from.subarray(src,src+512),dst);
        cpu.write(0x71,(src>>8)+2);
        cpu.write(0x73,(dst>>8)+2);
        state.a=to[dst+511];state.x=0;state.s=(state.s&127)|2;
        state.pc=0xd078;
        cpu.setState(state);
    }else cpu.step();
}else cpu.step();
