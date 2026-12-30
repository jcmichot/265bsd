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
const map=fs.readFileSync(process.argv[2]+'/kernel.map','utf8');
const hex=s=>parseInt(s,16);
const base=hex(map.match(/^CODE +([\dA-F]+)/m)[1])+hex(map.match(/v7\.o:\s+CODE +Offs=([\dA-F]+)/)[1]);
const listing=fs.readFileSync(process.argv[2]+'/v7.lst','utf8').split('\n');
function address(token,from=0){
  const row=listing.find(l=>l.includes(token)&&base+hex(l.slice(0,6))>=from);
  assert.ok(row,token);
  return base+hex(row.slice(0,6));
}
const labels={};
for(const line of fs.readFileSync(process.argv[2]+'/labels','utf8').split('\n')){
  const [,a,k]=line.split(/ +/);
  if(k)labels[k]=hex(a);
}
const sym=name=>labels['._'+name];
const wr=sym('syncblk'),cached=sym('cached'),cache=sym('cache');
function word(p,n){mem[p]=n;mem[p+1]=n>>8;}
function read(p){return mem[p]+256*mem[p+1];}
// WIP7. Fault injection immediately after the physical write and its
// readback. The real tag logic runs, device calls alone are intercepted.
function cacheCall(pc,a,x,fail){
    word(128,0x600);word(0x1fe,0x6ff);
    cpu.setState({...cpu.getState(),pc,sp:253,a,x});
    let ticks=30000,published=0;
    while(cpu.getPC()!==0x700&&--ticks){
        const s=cpu.getState();
        if(s.pc!==sym('io')&&s.pc!==sym('auxblock')){cpu.step();continue;}
        const ptr=read(128);
        assert.equal(mem[ptr+2],2);
        if(s.pc===sym('auxblock'))published++;
        word(128,ptr+3);
        cpu.setState({...s,pc:read(257+s.sp)+1,sp:s.sp+2,a:fail?0:1,x:0});
    }
    assert.ok(ticks);
    assert.equal(read(128),0x600);
    return [cpu.getState().a,published];
}
const tags=sym('tags');
mem[sym('second')]=0;mem[sym('writing')]=0;
mem[sym('noCache')]=0;
for(let i=0;i<512;i++)mem[cache+i]=mem[0x7600+i]=i^37;
for(const banks of [1,31]){
    mem[sym('bankCount')]=banks;
    word(cached,4000);
    const start=cpu.getCycles();
    cacheCall(wr,0,0,false);
    const publish=cpu.getCycles()-start;
    const cmp=cpu.getCycles();
    assert.equal(cacheCall(sym('differs512'),cache&255,cache>>8,false)[0],0);
    console.log('cycles',banks,publish,cpu.getCycles()-cmp);
}
mem[sym('second')]=0;mem[sym('writing')]=0;
for(const banks of [1,31]){
    mem[sym('bankCount')]=banks;
    for(const block of [1102,1150,4000,58000]){
        mem.fill(0,tags,tags+256);
        const present=()=>Array.from({length:128},(_,i)=>read(tags+2*i)).includes(block);
        word(cached,block);mem[sym('noCache')]=0;
        assert.deepEqual(cacheCall(wr,0,0,false),[1,1]);
        assert.ok(present());
        assert.deepEqual(cacheCall(wr,0,0,true),[0,0]);
        assert.equal(read(cached),0);assert.ok(!present());
        word(cached,block);mem[sym('noCache')]=1;
        assert.deepEqual(cacheCall(wr,0,0,false),[1,0]);
        assert.ok(!present());
    }
}
for(const ptr of [cache,0x9201]){
    for(let i=0;i<512;i++)mem[ptr+i]=mem[0x7600+i]=i^37;
    assert.equal(cacheCall(sym('differs512'),ptr&255,ptr>>8,false)[0],0);
    for(let i=0;i<512;i++){
        mem[ptr+i]^=1;
        assert.notEqual(cacheCall(sym('differs512'),ptr&255,ptr>>8,false)[0],0);
        mem[ptr+i]^=1;
    }
}
console.log('PASS cache invalidation, uncached writes, 1024 single-byte readback faults');
