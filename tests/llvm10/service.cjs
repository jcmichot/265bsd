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
// Measure service entry to stream entry. Stop before any device I/O.
const proc=fs.readFileSync('out/process.lst','utf8');
const symbol=name=>hex(proc.match(new RegExp('^([0-9A-F]+)r.*'+name+':','m'))[1]);
const stream=0xa000+symbol('_stream');
const table=hex(map.match(/^TASKDATA +([\dA-F]+)/m)[1])+
    hex(map.match(/process\.o:[\s\S]*?TASKDATA +Offs=([\dA-F]+)/)[1])+symbol('_table');
const init=fs.readFileSync('out/INIT');
mem.set(init.slice(labels['.__RTCIO_LOAD__']-0x9600),0x7800);
mem.set(fs.readFileSync('out/PROC'),0xa000);
mem.set(fs.readFileSync('out/PROCEX'),0x7200);
for(const op of [3,4]){
    let count=0;
    for(const pid of [0,1,7,31,32,63])for(let fd=0;fd<8;fd++){
        const handle=3+((pid+fd)%29);
        mem[labels['._pid']]=pid;
        mem[labels['._tasks']+pid*39+4+fd]=handle;
        mem[0x9f02]=op;
        mem[0x9f04]=fd;
        word(128,0x600);
        cpu.setState({...cpu.getState(),pc:labels['._service'],sp:253});
        const start=cpu.getCycles();
        while(cpu.getPC()!==stream){
            cpu.step();
            assert.ok(cpu.getCycles()-start<5000);
        }
        assert.equal(cpu.getState().a,op-3);
        assert.equal(read(read(128)),table+8*handle);
        assert.equal(read(labels['._caller']),labels['._owners']+pid*8);
        if(pid===0 && fd===3)console.log('DISPATCH',op,cpu.getCycles()-start);
        count++;
    }
    console.log('PASS stream arguments',op,count);
}
