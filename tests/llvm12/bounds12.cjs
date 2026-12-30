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
function run(pc,stop=-1){
  const entrySP=cpu.getState().sp; cpu.setPC(pc);
  for(let i=0;i<200;i++){
    if(stop<0 ? mem[cpu.getPC()]===96&&cpu.getState().sp===entrySP : cpu.getPC()===stop)return cpu.getState();
    cpu.step();
  }
  throw Error('loop at '+cpu.getPC());
}
const start=address('valid5:'),blk=variable('block5');
for(const second of [0,128]){
  mem[labels['._second']]=second;
  for(const end of [1027,8192,65090]){
    word(labels[second?'._end2':'._end'],end);
    for(let b=0;b<65536;b++){
      word(blk,b);
      const {a,x}=run(start);
      assert.equal(a+256*x,b>=(second?3:1026)&&b<end?b:0);
    }
  }
}
console.log('PASS map 393216');
const slot=address('mapping5:'),stop=address('ldx _hotIno',slot);
const off=variable('off5'),idx=variable('idx5');
for(let block=0;block<65536;block++){
  for(const rem of [0,255,256,511]){
    const pos=512*block+rem;
    word(off,pos);word(off+2,pos>>>16);
    run(slot,stop);
    assert.equal(read(idx),block);
  }
}
console.log('PASS transfer 262144');
// Execute the real addressOffset and all indirect index selection instructions.
const locate=address('locate5:'),ready=address('ready5:'),depth=variable('depth');
const descend=address('dec depth',address('descend5:')),mask=address('jsr pusha0',descend);
for(let i=0;i<65536;i++){
  word(idx,i);
  run(locate,ready);
  const d=i<10?0:i<138?1:i<16522?2:3;
  const rel=i-[0,10,138,16522][d];
  assert.equal(cpu.getState().x,d);
  assert.equal(read(idx),rel);
  mem[depth]=d;
  for(let j=d-1;j>=0;j--)assert.equal(run(descend,mask).a,(rel>>>(7*j))&127);
}
console.log('PASS V7 direct, single, double and triple 65536');
// PDP-11 length, EOF clipping, low-space and maximum-file checks.
const hot=labels['._hotIno']-65;
const superblock=labels['._super'];
const range=address('range5:'),clip=address('clip5:'),room=address('room5:');
const left=variable('left5'),max=33326080;
let checked=0;
for(const size of [0,1,255,256,511,512,513,65535,65536,65537,max-1,max,max+1]){
  word(hot+10,size);word(hot+8,size>>>16);
  for(const pos of [0,1,511,512,Math.max(0,size-1),size,size+1]){
    word(off,pos);word(off+2,pos>>>16);
    for(const len of [0,1,127,512,513,65535]){
      word(left,len);
      const valid=pos<=size&&size<=max;
      assert.equal(!!run(range).a,valid);
      if(!valid)continue;
      run(clip);
      assert.equal(read(left),Math.min(size-pos,len));
      word(left,len);
      for(const free of [0,3,4,256]){
        word(superblock+420,free);
        assert.equal(!!run(room).a,pos+len<=max&&(free>=4||pos+len<=Math.ceil(size/512)*512));
        checked++;
      }
    }
  }
}
console.log('PASS EOF and space',checked);
// Fixed load window of PROC. Return to a sentinel address via RTS.
mem.set(fs.readFileSync('out/PROC'),0xa000);
const proc=fs.readFileSync('out/process.lst','utf8');
const clear=0xa000+hex(proc.match(/^([0-9A-F]+)r.*clearImage5:/m)[1]);
let cases=0;
for(const end of [0x9b00,0x9d00,0xa000]){
  for(const start of [0x8000,0x8001,0x80ff,0x8aff,0x8b00,0x8b01,end-513,end-256,end-1,end]){
    const len=end-start;
    mem.fill(0x55,0x8000,0xa000);
    word(0x80,0x600);word(0x600,start);word(0x1fe,0x6ff);
    cpu.setState({...cpu.getState(),pc:clear,a:len&255,x:len>>8,sp:253});
    let limit=80000;
    while(cpu.getPC()!==0x700&&--limit)cpu.step();
    assert.ok(limit);
    assert.equal(read(0x80),0x602);
    for(let i=0x8000;i<0xa000;i++)assert.equal(mem[i],i>=start&&i<end?0:0x55);
    cases++;
  }
}
console.log('PASS exec clear',cases);
// WIP6. Execute linked functions with instrumented block I/O. Model
// eviction on release to catch stale parent reads across recursion.
const freeTree=address('.proc _freeTree'),alloc=address('_allocblk:');
const indir=address('.proc _indirect'),release=address('_release:');
const rd=labels['._readblk'],wr=labels['._syncblk'],sync=address('_syncsuper:');
const cache=labels['._cache'],cached=labels['._cached'];
const disk=new Map(),freed=[],events=[];
let errorBlock=-1;
function invoke(pc,a,params=[]){
    word(0x80,0x600);
    params.forEach((value,i)=>word(0x600+i*2,value));
    word(0x1fe,0x6ff);
    cpu.setState({...cpu.getState(),pc,a,x:0,sp:253});
    let budget=200000;
    while(cpu.getPC()!==0x700&&--budget){
        const s=cpu.getState(),b=s.a+256*s.x;
        if(![rd,wr,release,sync].includes(s.pc)){cpu.step();continue;}
        let result=1;
        if(s.pc===rd){
            events.push('r'+b);
            if(b===errorBlock||!disk.has(b))result=0;
            else {mem.set(disk.get(b),cache);word(cached,b);}
        }else if(s.pc===release){
            freed.push(b);
            mem.fill(255,cache,cache+512);
        }else if(s.pc===sync)events.push('super');
        else{
            events.push('w'+read(cached));
            disk.set(read(cached),mem.slice(cache,cache+512));
        }
        cpu.setState({...s,pc:read(257+s.sp)+1,sp:s.sp+2,a:result,x:0});
    }
    assert.ok(budget);
    assert.equal(read(128),0x600+2*params.length);
    return cpu.getState().a+256*cpu.getState().x;
}
function sector(block,entries){
    const data=new Uint8Array(512);
    for(const [idx,b] of entries){
        data[idx*4+2]=b;data[idx*4+3]=b>>8;
    }
    disk.set(block,data);
}
mem[labels['._second']]=0;
word(labels['._end'],65090);
sector(2000,[[0,2010],[127,2011]]);
sector(2010,[[64,2030]]);sector(2011,[[127,2040]]);
assert.equal(invoke(freeTree,3,[2000]),1);
assert.deepEqual(freed,[2030,2010,2040,2011,2000]);
console.log('PASS triple tree postorder',freed,'reads',events.length);
freed.length=0;errorBlock=2010;
assert.equal(invoke(freeTree,3,[2000]),0);
assert.deepEqual(freed,[]);errorBlock=-1;
for(let i=0;i<128;i++){
    sector(2000,[[i,3100+i]]);
    assert.equal(invoke(indir,0,[i,2000]),3100+i);
}
word(superblock+6,2);word(superblock+14,4096);word(superblock+420,256);
sector(2000,[]);events.length=0;
assert.equal(invoke(indir,1,[127,2000]),4096);
assert.deepEqual(events,['r2000','super','w4096','r2000','w2000']);
assert.equal(disk.get(2000)[511],16);
assert.ok(disk.get(4096).every(x=>x===0));
assert.equal(read(superblock+420),255);
word(superblock+10,4000);
sector(4000,[]);disk.get(4000)[0]=50;
assert.equal(invoke(alloc,0),4000);
assert.equal(read(superblock+6),50);
for(const n of [0,51,256,65535]){
    word(superblock+6,n);
    assert.equal(invoke(alloc,0),0);
}
word(superblock+6,1);disk.get(4000)[0]=51;
assert.equal(invoke(alloc,0),0);
console.log('PASS 128 indirect indices, allocation, refill, invalid counts and read failure');
// Validate the transfer plan and cc65 stack for all task slots. Only
// intercept device calls, leaving counter increments in the real image.
const sym=name=>labels['._'+name];
let plans=0;
for(const task of Array.from({length:64},(_,i)=>i)){
  for(const op of [1,2])for(const pages of [0,1,8,15])for(const mapped of [0,1]){
    for(const mode of ['disk','ram','borrow']){
      if(mode==='ram'&&task>29||mode==='borrow'&&task!==1)continue;
      mem[sym('swapLimit')]=mode==='ram'?31:1;
      mem[sym('borrowed')]=mode==='borrow'?1:2;
      if(mode==='ram')mem[sym('bankmap')+task+1]=task+1;
      mem[sym('native')+task]=0;
      mem[sym('mapped')+task]=mapped;
      mem[sym('pages')+task]=pages;
      word(sym('swapStart'),0xe1fc);
      word(128,0x600);mem[0x600]=op;word(0x1fe,0x6ff);
      const before=read(sym('contextBlocks'));
      cpu.setState({...cpu.getState(),pc:sym('swap'),sp:253,a:task,x:0});
      const plan=mapped?[15]:[...Array.from({length:pages},(_,i)=>i),15];
      let budget=20000,index=0;
      while(cpu.getPC()!==0x700&&--budget){
        const pc=cpu.getPC();
        if(pc!==sym('io')&&pc!==sym('moveblock')){cpu.step();continue;}
        const s=cpu.getState(),i=plan[index++],main=0x8000+512*i;
        if(mode==='disk'){
          assert.equal(pc,sym('io'));
          assert.equal(s.a+256*s.x,main);
          const p=read(128);
          assert.equal(read(p),0xe1fc+16*task+i);
          assert.equal(mem[p+2],op);
          word(128,p+3);
        }else{
          const aux=(mode==='ram'?0x6000:0xa000)+512*i;
          assert.equal(pc,sym('moveblock'));
          assert.equal(s.a,mode==='ram'?task+1:0);
          assert.equal(mem[0x74],op);
          assert.equal(read(0x70),op===1?aux:main);
          assert.equal(read(0x72),op===1?main:aux);
        }
        cpu.setState({...s,pc:read(257+s.sp)+1,sp:s.sp+2,a:1,x:0});
      }
      assert.ok(budget);
      assert.equal(index,plan.length);
      assert.equal(read(128),0x601);
      assert.equal(read(sym('contextBlocks')),(before+index)&65535);
      plans++;
    }
  }
}
console.log('PASS swap plans',plans);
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
