// Exécution sans interface graphique avec les modules TypeScript d'Apple2js.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const ts = require(process.env.DEPS+'/ts/lib/typescript.js');
require.extensions['.ts'] = (mod, path) => {
    const source = fs.readFileSync(path, 'utf8');
    const compilerOptions = {target: ts.ScriptTarget.ES2020, module: ts.ModuleKind.CommonJS};
    mod._compile(ts.transpileModule(source, {compilerOptions}).outputText, path);
};
const {CPU6502} = require(process.env.DEPS+'/cpu/js/cpu6502.ts');
// Exercise relocatable library members directly on a Rockwell 65C02.
const cpu=new CPU6502({flavor:'rockwell65c02'});
const mem=Buffer.alloc(65536);
cpu.addPageHandler({start:()=>0,end:()=>255,read:(p,o)=>mem[p*256+o],
    write:(p,o,v)=>{mem[p*256+o]=v;}});
const lib=fs.readFileSync(process.argv[2]||'out/libc.a');
const routines={};
for(let pos=2;pos<lib.length;){
    const len=lib.readUInt16LE(pos+24);
    const name=lib.toString('ascii',pos,pos+14).split('.')[0];
    routines[name]=lib.subarray(pos+42,pos+42+lib.readUInt16LE(pos+28));
    pos+=26+len+(len%2);
}
function run(fn,a,b){
    mem.fill(0);
    routines['w'+fn].copy(mem,0x8000);
    mem.writeDoubleLE(a,0x30);
    mem.writeDoubleLE(b,0x1e3);
    mem.writeUInt16LE(0x5fff,0x1e1);
    cpu.setState({pc:0x8000,a:mem[48],x:mem[49],y:0,sp:0xe0,s:32,cycles:0});
    for(let i=0;i<20000&&cpu.getPC()!==0x6000;i++)cpu.step();
    assert.equal(cpu.getPC(),0x6000);
    const state=cpu.getState();
    mem[48]=state.a;mem[49]=state.x;
    return fn===34?mem.readInt16LE(48):fn===29?mem.readInt32LE(48):mem.readDoubleLE(48);
}
let n=0;
for(const a of [0,1,-1,1.5,2.25,-3.75,16777217,2**40,1/8,Math.PI]){
    if(Math.abs(a)<2**30)assert.equal(run(29,a,0),Math.trunc(a));
    for(const b of [0,1,-1,3,7.25,1.5,-8,2**30,1/16,Math.E]){
        const results=[a+b,a-b,a*b,a/b,Math.sign(a-b)];
        for(let i=0;i<5;i++){
            if(!b&&i===3)continue;
            const got=run(30+i,a,b),want=results[i];
            assert(Math.abs(got-want)<=Math.abs(want)*2e-15,[30+i,a,b,got,want].join(' '));
            n++;
        }
    }
}
console.log(n,'binary64 arithmetic checks passed');
