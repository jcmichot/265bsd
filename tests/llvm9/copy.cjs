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
// Exercise both directions with page crossings and sentinel bytes.
const cache=labels['._cache'], data=0x81ed;
assert.ok(cache);
const entry=address('copy5:');
for(const put of [0,1]){
  for(let n=0;n<=512;n++){
    const offset=(512-n) & 127;
    const source=put?data:cache+offset, dest=put?cache+offset:data;
    mem.fill(0xcc,dest-1,dest+n+1);
    for(let i=0;i<n;i++)mem[source+i]=(i*113+n)&255;
    word(variable('off5'),offset);
    word(variable('data5'),data);
    word(variable('count5'),n);
    mem[variable('put5')]=put;
    word(0x1fe,0x6ff);
    cpu.setState({...cpu.getState(),pc:entry,sp:253});
    const begin=cpu.getCycles();
    while(cpu.getPC()!==0x700){
      cpu.step();
      assert.ok(cpu.getCycles()-begin<12000);
    }
    assert.deepEqual(mem.slice(dest,dest+n),mem.slice(source,source+n));
    assert.equal(mem[dest-1],0xcc);
    assert.equal(mem[dest+n],0xcc);
    if([64,128,256,512].includes(n))console.log('COPY',put,n,cpu.getCycles()-begin);
  }
}
console.log('PASS 1026 V7 copies');
