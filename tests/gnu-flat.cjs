// CPU-only execution test. No Apple II MMU or operating system.
// Stop on any unknown trap. This harness never evaluates shell syntax.
const fs=require('node:fs');
const path=require('node:path');
const assert=require('node:assert/strict');
const deps=path.resolve(process.argv[2]);
const dir=path.resolve(process.argv[3],'banks');
const ts=require(path.join(deps,'ts/lib/typescript.js'));
require.extensions['.ts']=(mod,file)=>{
    const text=fs.readFileSync(file,'utf8');
    mod._compile(ts.transpileModule(text,{compilerOptions:{
        target:ts.ScriptTarget.ES2020,module:ts.ModuleKind.CommonJS}}).outputText,file);
};
const {CPU6502}=require(path.join(deps,'cpu/js/cpu6502.ts'));
const cpu=new CPU6502({flavor:'rockwell65c02'});
const load=name=>fs.readFileSync(path.join(dir,name));
const m=load('data.bin');
load('layout').copy(m,0x8000);
const {banks}=JSON.parse(load('segments.json'));
const pages=Array.from({length:banks},(_,i)=>load('bank'+i));
let bank=-1,output='',switches=0;
cpu.addPageHandler({start:()=>0,end:()=>255,
    read:(p,b)=>m[p*256+b],write:(p,b,v)=>{m[p*256+b]=v;}});
m.write(process.argv[4]||'--version',0x9d00);
cpu.reset();
cpu.setPC(0x8000);
try{
    for(let i=0;i<5000000;i++){
        const pc=cpu.getPC();
        if((pc<0x8000||pc>=0x9800)&&!(pc>=0xa000&&m[pc]===0x4c))throw Error('invalid PC '+pc.toString(16));
        if(m[pc]){cpu.step();continue;}
        const op=m[pc+1],state=cpu.getState();
        let a=0;
        switch(op){
            case 91: if(m[0x9f04]===0){a=255;break;}if(m[0x9f04]===6){a=Number(m[0x9f05]<3);break;}throw Error("file op "+m[0x9f04]);
            case 116: a=255;break;
            case 20: a=8;break;
            case 66: a=1;break;
            case 76: a=8;break;
            case 48: a=0;break;
            case 65: if(!m[0x9f04]){m.write("/\0",0x9f80);break;}throw Error("console");
            case 5: a=255;break;
            case 81:
                bank=m.readUInt16LE(0x9f04);
                if(bank>=banks)throw Error('bad bank '+bank);
                pages[bank].copy(m,0x9000);
                switches++;
                break;
            case 4:
                a=m[0x9f05];
                output+=m.toString('latin1',0x9f80,0x9f80+a);
                break;
            case 60:
                console.log({output,switches,status:m[0x9f04],instructions:i});
                assert.equal(m[0x9f04],Number(process.argv[5]||0));
                if(process.argv.length>6)assert.equal(output,process.argv[6]);
                if(!process.argv[4])assert.match(output,/2\.05b/);
                process.exit(0);
            default:throw Error('unhandled BRK '+op+' arg '+m[0x9f04]);
        }
        cpu.setState({...state,a,pc:pc+2});
    }
    throw Error('instruction limit');
}catch(e){
    console.error({bank,output,switches,state:cpu.getState()});
    throw e;
}
