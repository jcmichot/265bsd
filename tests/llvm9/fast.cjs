// Exécution sans interface graphique avec les modules TypeScript d'Apple2js.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const ts = require('./deps/ts/lib/typescript.js');
require.extensions['.ts'] = (mod, path) => {
    const source = fs.readFileSync(path, 'utf8');
    const compilerOptions = {target: ts.ScriptTarget.ES2020, module: ts.ModuleKind.CommonJS};
    mod._compile(ts.transpileModule(source, {compilerOptions}).outputText, path);
};
const {CPU6502} = require('./deps/cpu/js/cpu6502.ts');
// Exécuter les fragments après édition de liens sur un bus RAM linéaire.
const mem=new Uint8Array(65536);
mem.set(fs.readFileSync(process.argv[2]+'/kernel'),0x1000);
const cpu=new CPU6502({flavor:'rockwell65c02'});
cpu.addPageHandler({start:()=>0,end:()=>255,
  read:(page,offset)=>mem[page*256+offset],
  write:(page,offset,value)=>{mem[page*256+offset]=value;}});
const hex=s=>parseInt(s,16);
const labels={};
for(const line of fs.readFileSync(process.argv[2]+'/labels','utf8').split('\n')){
  const [,a,k]=line.split(/ +/);
  if(k)labels[k]=hex(a);
}
const sym=name=>labels['._'+name];
// Identify the trap prologue in the linked image. Exercise every possible
// low byte of the return PC, including a BRK opcode at $80fe and $80ff.
const trap=Buffer.from(mem).indexOf(Buffer.from('48da5ababd04012910','hex'));
assert.ok(trap>=0x1000);
mem[0xfffe]=trap;
mem[0xffff]=trap>>8;
mem[sym('pid')]=0;
mem[sym('maxproc')]=32;
mem[0x37a]=12;
mem[0x3cd]=9;
mem[sym('tasks')+1]=mem[sym('suDepth')]=0;
for(let j=0;j<8;j++){
    mem[sym('owners')+j]=20+j;
    mem[sym('identities')+36+j]=60+j;
}
for(let pc=0x8000;pc<0x8100;pc++){
    for(const [op,result] of [[20,12],[64,32],[66,9],[6,255],[3,255],[4,255],[19,255],[24,24],[47,26]]){
        mem[pc]=0;
        mem[pc+1]=op;
        mem.fill(255,0x9f00,0x9f90);
        cpu.setState({...cpu.getState(),pc,sp:230,a:17,x:99,y:42});
        for(let i=0;i<120 && cpu.getPC()!==pc+2;i++)cpu.step();
        const s=cpu.getState();
        assert.deepEqual([s.pc,s.sp,s.x,s.y,s.a,mem[0x9f03]],
                         [pc+2,230,99,42,result,result]);
        if(op===47)assert.deepEqual([...mem.slice(0x9f80,0x9f8a)],
                                    [22,23,60,61,62,63,64,65,66,67]);
    }
}
console.log('PASS 2304 BRK returns');
// A valid descriptor index must reach the normal service with the opcode
// intact. Only the scheduler can decide whether it refers to an open file.
const dispatch=mem.findIndex((v,i)=>i>trap && i<trap+512 && v===0xc9 &&
    mem[i+1]===1 && mem[i+2]===0xf0 && mem[i+4]===0xc9 && mem[i+5]===0);
assert.ok(dispatch>trap);
for(const op of [3,4,6,19]){
    for(let fd=0;fd<256;fd++){
        mem[0x8000]=0;
        mem[0x8001]=op;
        mem[0x9f04]=fd;
        cpu.setState({...cpu.getState(),pc:0x8000,sp:230});
        const expected=fd<8?dispatch:0x8002;
        for(let i=0;i<120 && cpu.getPC()!==expected;i++)cpu.step();
        assert.equal(cpu.getPC(),expected);
        assert.equal(cpu.getState().a,fd<8?op:255);
    }
}
console.log('PASS 1024 descriptor dispatches');
