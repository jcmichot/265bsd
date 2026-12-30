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
mem.set(fs.readFileSync('out/kernel'),0x1000);
const cpu=new CPU6502({flavor:'rockwell65c02'});
cpu.addPageHandler({start:()=>0,end:()=>255,
  read:(page,offset)=>mem[page*256+offset],
  write:(page,offset,value)=>{mem[page*256+offset]=value;}});
const map=fs.readFileSync('out/kernel.map','utf8');
const hex=s=>parseInt(s,16);
const base=hex(map.match(/^CODE +([\dA-F]+)/m)[1])+hex(map.match(/v7\.o:\s+CODE +Offs=([\dA-F]+)/)[1]);
const listing=fs.readFileSync('out/v7.lst','utf8').split('\n');
function address(token,from=0){
  const row=listing.find(l=>l.includes(token)&&base+hex(l.slice(0,6))>=from);
  assert.ok(row,token);
  return base+hex(row.slice(0,6));
}
const labels={};
for(const line of fs.readFileSync('out/labels','utf8').split('\n')){
  const [,a,k]=line.split(/ +/);
  if(k)labels[k]=hex(a);
}
const bss=hex(map.match(/^BSS +([\dA-F]+)/m)[1])+hex(map.match(/v7\.o:[\s\S]*?BSS +Offs=([\dA-F]+)/)[1]);
const variable=k=>address(k+':')-base+bss;
function word(p,n){mem[p]=n;mem[p+1]=n>>8;}
function read(p){return mem[p]+256*mem[p+1];}
// Count instructions between entry and the first instruction after the loop.
function span(name,pc,stop){
    cpu.setPC(pc);
    const start=cpu.getCycles();
    while(cpu.getPC()!==stop){
        cpu.step();
        assert.ok(cpu.getCycles()-start<100000);
    }
    console.log(name,cpu.getCycles()-start);
}
const guard=fs.readFileSync('out/GUARD');
mem.set(guard,0x6b00);
for(const [name,signature,src,dst] of [
    ['SAVE','b5209d409f',0x20,0x9f40],
    ['RESTORE','bd409f9520',0x9f40,0x20]]){
    const i=guard.indexOf(Buffer.from(signature,'hex'));
    assert.ok(i>=2 && guard[i-2]===0xa2);
    const branch=guard.indexOf(Buffer.from('ca10','hex'),i);
    assert.ok(branch>i && branch<i+30);
    for(let n=0;n<64;n++)mem[src+n]=n+5;
    mem.fill(0,dst,dst+64);
    span(name,0x6b00+i-2,0x6b00+branch+3);
    assert.deepEqual(mem.slice(dst,dst+64),mem.slice(src,src+64));
}
mem.set(fs.readFileSync('out/PROC'),0xa000);
const proc=fs.readFileSync('out/process.lst','utf8');
const task=0xa000+hex(proc.match(/^([0-9A-F]+)r.*copyTask5:/m)[1]);
word(labels['.ptr1'],0x8000);
word(labels['.ptr2'],0x8100);
for(let n=0;n<39;n++)mem[0x8000+n]=n+1;
cpu.setState({...cpu.getState(),y:38});
span('FORK_TASK',task,mem.indexOf(0x10,task)+2);
assert.deepEqual(mem.slice(0x8100,0x8127),mem.slice(0x8000,0x8027));
const clear=0xa000+hex(proc.match(/^([0-9A-F]+)r.*clearImage5:/m)[1]);
word(0x80,0x600);word(0x600,0x8000);word(0x1fe,0x6ff);
cpu.setState({...cpu.getState(),a:0,x:32,sp:253});
span('EXEC_CLEAR_8192',clear,0x700);
