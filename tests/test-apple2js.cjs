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
const RAM = require('./deps/apple/js/ram.ts').default;
const MMU = require('./deps/apple/js/mmu.ts').default;
const path = require('node:path');
const Module = require('node:module');
const resolve = Module._resolveFilename;
Module._resolveFilename = function(name,...args) {
    if(name.startsWith('js/')) name=path.resolve('./deps/apple',name);
    if(name==='@whscullin/cpu6502') name=path.resolve('./deps/cpu/js/cpu6502.ts');
    return resolve.call(this,name,...args);
};
const SmartPort = require('./deps/apple/js/cards/smartport.ts').default;
const ROM = require('./deps/apple/js/roms/system/apple2enh.ts').default;
const tick = ()=>new Promise(r=>setImmediate(r));
const diskRom=require('./deps/apple/js/roms/cards/disk2.ts').BOOTSTRAP_ROM_16;
async function boot(nb,card,slot=Number(process.env.SLOT||3),quick=false) {
    const cpu = new CPU6502({flavor:'rockwell65c02'});
    const sp = new SmartPort(cpu,null,{block:false});
    // Les deux JMP absolus du firmware synthétique visent le slot 7.
    // Les reloger dans le slot 6 pour le test de la carte réseau en 7.
    const cslot=Number(process.env.CLOCK_SLOT||4);
    const drive=slot===7||cslot===7?6:7;
    const driveBase=0x80+drive*16;
    if(drive!==7) {
        sp.rom=Uint8Array.from(sp.rom);
        sp.rom[0x55]=sp.rom[0x58]=0xc0+drive;
    }
    const bytes=Uint8Array.from(fs.readFileSync(process.env.IMAGE||'out/bsd65.po'));
    const initial=Buffer.from(bytes);
    await sp.setBinary(1,'bsd65','po',bytes.buffer);
    if(quick==='prodos'||process.env.TMP_TEST){
        const data=Buffer.alloc(64*512);
        const dir=1024;
        data[dir+4]=0xf4;data.write('TEST',dir+5);
        data[dir+35]=39;data[dir+36]=13;data[dir+39]=6;data[dir+41]=64;
        function entry(index,name,kind,block,size){
            const base=dir+4+index*39;
            data[base]=kind*16+name.length;data.write(name,base+1);
            data[base+17]=block;data.writeUIntLE(size,base+21,3);
        }
        entry(1,'HELLO',1,7,9);data.write('PRODOSOK\r',7*512);
        entry(2,'LONG',2,8,521);data[8*512]=9;data[8*512+1]=10;
        data.fill(65,9*512,10*512);data.write('SAPLING!\r',10*512);
        entry(3,'TREE',3,11,9);data[11*512]=8;data.write('TREEFILE\r',9*512);
        entry(4,'SUB',13,12,512);
        const child=12*512+43;
        data[child]=0x15;data.write('INNER',child+1);
        data[child+17]=13;data[child+21]=7;data.write('NESTED\n',13*512);
        data.fill(255,6*512+2,6*512+8);
        await sp.setBinary(2,'prodos','po',Uint8Array.from(data).buffer);
    }
    if(quick==='stress')await sp.setBinary(2,'auxiliary','po',bytes.slice().buffer);
    const blocks=bytes.length/512;
    if(quick==='readonly')sp.writeBlock=async()=>0x2b;
    if(quick==='discard')sp.writeBlock=async()=>0;
    let auxTraffic=0,diskReads=0,diskWrites=0,bankSwitches=0;
    if(quick==='bench'){
        const read=sp.readBlock.bind(sp),write=sp.writeBlock.bind(sp);
        sp.readBlock=(...args)=>{diskReads++;return read(...args);};
        sp.writeBlock=(...args)=>{diskWrites++;return write(...args);};
    }
    const main=new RAM(0,191);
    const banks=Array.from({length:nb},()=>new RAM(0,191));
    let bank=0;
    const aux={
        read:(p,o)=>{auxTraffic++;return banks[bank].read(p,o);},
        write:(p,o,v)=>{auxTraffic++;banks[bank].write(p,o,v);}
    };
    const video={bank0:()=>main,bank1:()=>aux};
    const keys=[];
    const peripherals=quick==='services';
    const clockROM=require('./deps/apple/js/roms/cards/thunderclock.ts').rom;
    const ssc={5:56,7:24,11:1,12:49};
    let serialText='';
    const serialKeys=[];
    let deadline=Infinity, latch=0, enabled=false;
    const model=process.env.RTC_MODEL||'tm';
    const tm=process.env.TIMER==='2'&&model==='tm';
    let tc=0,tcIndex=0;
    const tcBytes=[0x56,0x34,0x12,0x17,0xc4];
    const timer=tm||process.env.TIMER==='1';
    let ack=0,irqCount=0;
    // Deux VIA distinctes. T1 se recharge même lorsque le CPU masque IRQ.
    // Interface 6821 et protocole du microcontrôleur AppleMouse.
    const ms=Number(process.env.MOUSE_SLOT||0);
    const signature={5:56,7:24,11:1,12:32,251:214,255:1};
    let mouseDue=Infinity,hz=60,mousePending=false,portB=0,data=0,reply=0,ctrlA=0,ctrlB=0;
    let initPhase=false;
    function mouseIO(reg,v){
        if(v===undefined)return [reply,ctrlA,portB,ctrlB][reg];
        if(reg===1)ctrlA=v;
        if(reg===3)ctrlB=v;
        if(reg===0&&(ctrlA&4))data=v;
        if(reg!==2||!(ctrlB&4)||process.env.MOUSE_STUCK)return;
        if((portB&32)&&!(v&32)){
            if(data===0x90||data===0x91)hz=data===0x91?50:60;
            if(data===0x50){initPhase=!initPhase;reply=255;}
            if(data===8){
                assert.ok(!initPhase);
                mouseDue=cpu.getCycles()+1022727/hz;
            }
            if(data===0)mouseDue=Infinity;
            if(data===32){
                reply=mousePending?8:0;
                mousePending=false;
            }
        }
        portB=(v&62)|((v&32)?128:0)|((v&16)?0:64);
    }
    const mb=Number(process.env.MB_SLOT||0);
    // Phasor native chip selects: bit 4 = VIA 1, bit 7 = VIA 2.
    // The guest must never broadcast writes or access the sound ports.
    const nativePhasor=process.env.PHASOR_MODE==='native';
    function viaOffset(o) {
        if (!process.env.PHASOR_MODE) return process.env.MB_MIRROR ? o&127 : o;
        if (nativePhasor) {
            if (o<16 || (o&0x60)) return -1;
            if ((o&0x90)===0x90) return -1;
        }
        return (process.env.MB_MIRROR ? 0 : o&128) | (o&15);
    }
    const via=new Uint8Array(256);
    via[14]=via[142]=128;
    let due=Infinity, period=0, tcDue=Infinity;
    let loops=0;
    let resume=-1, entry=0, cycles=0, samples=0;
    const pia=new Uint8Array(4);

    const base=0x84+16*slot;
    const cs=quick==='crystal'||quick==='both'?new (require('./cs8900.cjs').Crystal)():null;
    let active=false, reads=0;
    const io={
        reset(){},
        read(p,o){
            // Hors du pont Lua, injecter les options lors du scan des ROM.
            if(process.env.EVENT_TEST&&p===193&&o===0){
                main.write(2,252,Number(process.env.MOUSE_HZ||60));
                main.write(2,253,Number(process.env.PREFERENCE||0));
            }
            if(ms&&p===192+ms)return signature[o]||0;
            if(mb&&p===0xc0+mb){
                o=viaOffset(o);
                if(o<0)return 0;
                if(o===13)return cpu.getCycles()>=due?0xc0:0;
                if(o===4&&due<=cpu.getCycles()){
                    do due+=period;while(due<=cpu.getCycles());
                }
                return via[o];
            }
            if((tm||model==='tc')&&p===0xc0+cslot)return clockROM[o];
            if(peripherals&&p===0xc2)return ssc[o]||0;
            if(peripherals&&p===0xc5)return clockROM[o];
            if(drive!==6 && p===0xc6 && slot!==6) return diskRom[o];
            return p===0xc0+drive?sp.read(p,o):0;},
        write(p,o,v){
            if(mb&&p===0xc0+mb){
                o=viaOffset(o);
                if(process.env.PHASOR_MODE)
                    assert.ok([4,5,6,11,14,134].includes(o),'unexpected VIA write '+o);
                via[o]=v;
                if(o===14)via[o]=(v&128)?v:128;
                if(o===5){
                    period=via[4]+v*256+2;
                    due=cpu.getCycles()+period;
                }
                return;
            }
            if(process.env.TIMER!=='1'||p!==0xc4)return;
            if(o===14) enabled=Boolean(v&128);
            if(o===4) latch=v;
            if(o===5) deadline=cpu.getCycles()+latch+256*v;
        },
        ioSwitch(o,v) {
            if(ms&&(o>>4)===8+ms&&(o&15)<4)return mouseIO(o&3,v);
            // Modèle de la PIA. Une IRQ non acquittée reste active.
            const delta=o-(0x80+16*cslot);
            if(model==='tc'&&process.env.TC_IRQ){
                if(delta===8){tcDue=cpu.getCycles()+15980;return 0;}
                if(delta===0&&v!==undefined)tcDue=v===64?cpu.getCycles()+15980:Infinity;
                if(delta===0&&v===undefined&&cpu.getCycles()>=tcDue)return 32;
            }
            if(model==='tc'&&delta>=0&&delta<4){
                if(delta!==0)return 0;
                if(v!==undefined){
                    if(v===28){
                        tcIndex=0;
                        // Horloge BCD dependante des cycles pour le test de time.
                        if(process.env.TC_RUN){
                            const seconds=Math.floor(cpu.getCycles()/1023000);
                            const bcd=n=>16*Math.floor(n/10)+n%10;
                            tcBytes[0]=bcd(seconds%60);
                            tcBytes[1]=bcd(Math.floor(seconds/60)%60);
                        }
                    }
                    if(v===10&&tc===8)tcIndex++;
                    tc=v;
                }
                return ((tcBytes[tcIndex>>3]>>(tcIndex&7))&1)<<7;
            }
            if(tm&&delta>=0&&delta<=3) {
                o=0xc0+delta;
                if(v!==undefined) {
                    pia[o-0xc0]=v;
                    if(o===0xc1){
                        enabled=v===5 && !process.env.NOIRQ;
                        deadline=cpu.getCycles()+1000;
                    }
                } else if(o===0xc0){
                    if(enabled&&cpu.getCycles()>=deadline){
                        ack++;deadline=cpu.getCycles()+1000;
                    }
                    // PIA register fixture, 2024-02-29 23:59:58.
                    const d0=new Date(Date.UTC(2024,1,29,23,59,58)+Math.floor(cpu.getCycles()/1023000)*1000);
                    const bcd=n=>[n%10,Math.floor(n/10)];
                    const digits=[...bcd(d0.getUTCSeconds()),...bcd(d0.getUTCMinutes()),
                        ...bcd(d0.getUTCHours()),4,...bcd(d0.getUTCDate()),...bcd(d0.getUTCMonth()+1),4,2];
                    if(process.env.NOIRQ){
                        const d=new Date(Date.UTC(2024,2,1)+Math.floor(cpu.getCycles()/1023000)*1000);
                        const sec=d.getUTCSeconds(),min=d.getUTCMinutes();
                        digits.splice(0,13,sec%10,Math.floor(sec/10),min%10,Math.floor(min/10),0,0,5,1,0,3,0,4,2);
                    }
                    if(process.env.BADYEAR)digits[12]=Number(process.env.BADYEAR);
                    if(pia[2]>=48&&pia[2]<=60)return digits[pia[2]-48];
                }
                if(o===0xc1&&enabled&&cpu.getCycles()>=deadline)return 0x85;
                return pia[o-0xc0];
            }
            if(peripherals && o>=0xa8 && o<=0xab) {
                if(o===0xa9)return 16+(serialKeys.length?8:0);
                if(o===0xa8 && v!==undefined)serialText+=String.fromCharCode(v);
                if(o===0xa8 && v===undefined)return serialKeys.shift()||0;
                return 0;
            }
            if(o===0 && v===undefined) {
                if(active) reads++;
                return keys.length?keys[0]|128:0;
            }
            if(o===0x10) { keys.shift(); reads=0; return 0; }
            if(o===0x73 && v!==undefined) {bankSwitches++;bank=v%nb;}
            if(active && v!==undefined && o>=0xe0 && o<=0xe7 && slot!==6 && drive!==6)
                throw Error("écriture sur le contrôleur Disk II");
            if(active && v!==undefined && o>=driveBase+4 && o<=driveBase+7)
                throw Error("écriture sur le slot de démarrage");
            if((o&0xf0)===driveBase) return sp.ioSwitch(o,v);
            if(cs&&o>=0xd0&&o<0xe0)return cs.access(o-0xd0,v);
            if(card && o>=base && o<base+4) return card.access(o-base,v);
            return 0;
        }
    };
    const vm=new Proxy({},{get:()=>()=>false});
    const mmu=new MMU(cpu,vm,video,video,video,video,io,[main,aux],new ROM());
    if(model==='nsc'){
        const read=mmu.read.bind(mmu);
        const unlock=[0xc5,0x3a,0xa3,0x5c,0xc5,0x3a,0xa3,0x5c];
        const stamp=[0,0x56,0x34,0x12,4,0x17,0x12,0x26];
        let match=-1;
        mmu.read=(p,o)=>{
            const v=read(p,o);
            if(p!==0xc3)return v;
            if(o===4){
                if(match>=64){
                    const i=match++-64;
                    if(match===128)match=-1;
                    return (v&254)|((stamp[i>>3]>>(i&7))&1);
                }
                match=0;
            }else if(match>=0&&match<64){
                match=(o===((unlock[match>>3]>>(match&7))&1))?match+1:-1;
            }
            return v;
        };
    }
    cpu.addPageHandler(mmu);
    cpu.reset();
    function screen(raw=false){
        const picture=Array.from({length:24},(_,i)=>{
            const a=1024+128*(i%8)+40*Math.floor(i/8);
            return Array.from({length:80},(_,x)=>{
                const b=a+(x>>1);
                const v=(x%2?main:banks[0]).read(b>>8,b&255);
                if(raw && v<128) {
                    const char=v<32?v+64:v;
                    return '\x1b[7m'+String.fromCharCode(char===127?32:char)+'\x1b[0m';
                }
                return String.fromCharCode((v&127)<32||v===255?32:v&127);
            }).join('').trimEnd();
        }).join('\n');
        return raw?picture:picture.trim();
    }
    // Reading process.env for every instruction dominates long builds.
    const {SELF_TEST,EVENT_TEST,MB_SILENT,MOUSE_SILENT}=process.env;
    function step(){
                if(SELF_TEST && cpu.getPC()===0x8000 && cpu.read(0x7584)>0 && cpu.read(0x7584)<128){
                    const high=cpu.read(0x7580)+256*cpu.read(0x7581);
                    const first=cpu.read(0x7584),end=cpu.read(0x75b2);
                    if(high>255 && end-first===1+(high>>6))
                        console.log("LR last index",high,"tree pages",end-first);
                }
                if(EVENT_TEST&&cpu.getPC()===0x8000&&cpu.read(0x8000)===0x4c&&
                   cpu.read(0x8001)===0&&cpu.read(0x8002)===128)loops++;
                cpu.step();
                const now=cpu.getCycles();
                if(resume===cpu.getPC()){
                    if(now-entry<500){cycles+=now-entry;samples++;}
                    resume=-1;
                }
                if(now>=mouseDue){
                    mouseDue+=1022727/hz;
                    if(!MOUSE_SILENT)mousePending=true;
                }
                if(mousePending||(enabled&&now>=deadline)||now>=tcDue||
                   ((via[14]&64)&&now>=due&&!MB_SILENT)) {
                    const old=cpu.getPC();
                    cpu.irq();
                    if(old!==cpu.getPC()) {
                        resume=old;entry=now;
                        if(tm)irqCount++;
                        else deadline=Infinity;
                    }
                }
    }
    const seen=new Set();
    async function until(cmd,expected) {
        reads=0;
        // Supply credentials only to the emulated console on private images.
        // Never queue keystrokes while the Apple ROM is still probing slots.
        let attempted=false;
        if(cmd) keys.push(...Buffer.from(cmd+'\r'));
        for(let chunk=0;chunk<(process.env.SELF_TEST?1200000:process.env.INIT_TEST?300000:80000);chunk++){
            for(let i=0;i<2000;i++){
                const pc=cpu.getPC();
                if([0xc000+256*drive,0x801,0x1000].includes(pc)) seen.add(pc);
                if(pc===0x1000) active=true;
                step();
                if(i===1999 && active && !attempted && !keys.length && reads>3 &&
                   screen().endsWith('login:') && process.env.NO_AUTOLOGIN!=='1'){
                    keys.push(...Buffer.from('root\rroot\r'));
                    attempted=true;
                    if(expected==='Cards: last scan')expected='Welcome to 2.65BSD';
                    reads=0;
                }
                if(reads>3 && keys.length===0 && !serialKeys.length && active && i===1999 && (screen().endsWith("# _")||screen().endsWith("bash$ _"))) {
                    const s=screen();
                    if(!s.includes(expected)) throw Error(cmd+'\n'+s);
                    if(expected) {
                        const reply=s.split('\n').at(-2);
                        console.log('%s => %s',cmd||'ROM RESET',reply || expected.trim());
                    }
                    if(cmd==='swap') {
                        const counters=s.match(/RAM (\d+) DISK (\d+)/);
                        assert.ok(counters && Number(counters[nb>2?1:2])>0);
                    }
                    return;
                }
            }
            await tick();
        }
        throw Error('timeout '+cmd+' PC='+cpu.getPC().toString(16)+'\n'+screen());
    }
    if(quick==='readonly'||quick==='discard'||process.env.PHASOR_MODE)await until('','Welcome to 2.65BSD');
    else await until('','Cards: last scan');
    assert.equal(seen.size,3);
    if(process.env.MAKE_FLOW){
        await until('cd /tmp','');
        await until('make -f /usr/src/pcc/Makefile','');
        console.log(screen().split('\n').slice(-6));
        await until('ls -l pccflow','3194');
        fs.writeFileSync(process.env.MAKE_FLOW,Buffer.from((await sp.getBinary(1)).data));
        console.log('MAKE FLOW PASS');return null;
    }
    if(process.env.INIT_TEST){
        await until('cd /tmp','');
        for(const n of ['init','initmain']){
            await until('pcc -c /usr/src/pcc/'+n+'.c','OBJECT BYTES');
        }
        await until('ld -X -o temp init.o initmain.o -lc','');
        console.log(screen().split('\n').slice(-5));
        await until('cp temp /initstage','');
        fs.writeFileSync(process.env.INIT_TEST,Buffer.from((await sp.getBinary(1)).data));
        console.log('INIT BUILT');return null;
    }
    if(process.env.FLOW_TEST){
        // Keep both generations available to the offline disk verifier.
        await until('mkdir /stage','');
        await until('cd /stage','');
        for(let gen=1;gen<=2;gen++){
            await until('pcc -c -o f'+gen+'.o /usr/src/pcc/flow.c','OBJECT BYTES');
            await until('ld -M -o g'+gen+' f'+gen+'.o -lc','');
            await until('ls -l g'+gen,'3194');
            if(gen===1){
                await until('mv /lib/pccflow /lib/flow0','');
                await until('cp g1 /lib/pccflow','');
                await until('cmp g1 /lib/pccflow && echo INSTALLED','\nINSTALLED\n');
            }
        }
        await until('pcc -o check /usr/src/pcc/local.c','OBJECT BYTES');
        await until('check','\n6 0 8');
        await until('fsck','FSCK OK');
        fs.writeFileSync(process.env.FLOW_TEST,Buffer.from((await sp.getBinary(1)).data));
        console.log('FLOW BUILT',nb);return null;
    }
    if(process.env.TMP_TEST){
        const stage=process.env.TMP_TEST;
        console.log(screen());
        if(stage==='boot2'){
            await until('cat /tmp/sub/test','NO FILE');
            await until('cat /ram/run','NO FILE');
            await until('cat /pro/hello','PRODOSOK');
            await until('umount /pro','unmounted');
            await until('cat /etc/mtab','NO FILE');
        }else if(stage==='cc'){
            await until('cc -o trial /usr/src/pcc/test.c','OBJECT BYTES');
            await until('trial','\nE');
            await until('c4 -E /usr/src/pcc/test.c','main');
        }else{
            await until('mount','AUX /ram + /tmp: 0/');
            await until('mkdir /tmp/sub','');
            await until('write /tmp/sub/test first','SAVED');
            await until('write /ram/run second','SAVED');
            await until('cd /tmp/sub; cat test','\nfirst\n');
            await until('cd /; cat /ram/run','\nsecond\n');
            await until('df -h','AUX /ram + /tmp: 2/');
            await until('cp /bin/pccg16 /tmp/large','');
            await until('cmp /tmp/large /bin/pccg16 && echo MATCH','\nMATCH\n');
            await until('mount',nb===1?'23/23':'34/2039');
            await until('rm /tmp/large','REMOVED');
            await until('mount','AUX /ram + /tmp: 2/');
            await until('mount -t prodos hd2','ProDOS /pro RO');
            await until('cat /etc/mtab','/dev/hd2 /pro prodos ro');
        }
        await until('fsck','FSCK OK');
        if(stage==='boot1')fs.writeFileSync(process.env.REBOOT_IMAGE,Buffer.from((await sp.getBinary(1)).data));
        console.log('TMP PASS',nb,stage);return null;
    }
    if(process.env.KR_TEST){
        for(const [name,out] of [['matrix','12 2 24 S'],['indirect','7 15 23'],['globals','8 7 66 0']]){
            await until("pcc -o trial /usr/src/pcc/"+name+".c","OBJECT BYTES");
            await until("trial","\n"+out);
            await until("rm trial","REMOVED");
        }
        console.log('KR PASS',nb);return null;
    }
    if(process.env.STAGE170){
        const unit=process.env.STAGE170;
        assert.ok(['front','back'].includes(unit));
        await until('cd /usr/src/pcc','');
        const base='/tmp/'+unit;
        await until('cc -S -o '+base+'.s '+unit+'.c','');
        console.log(screen().split('\n').slice(-4).join('\n'));
        await until('ls -l '+base+'.s','');
        console.log(screen().split('\n').slice(-3).join('\n'));
        const obj='/'+unit+'.o';
        const prefix='/'+unit[0];
        await until('as -o '+obj+' '+base+'.s','OBJECT BYTES');
        await until('ls -l '+obj,obj);
        // The + entries in front.gl live in the last module. Keep
        // parse65 with program by cutting before the parser loop.
        const limit=' 11200';
        await until('osplit '+obj+' '+prefix+limit,'00.o ');
        console.log(screen().split('osplit ').at(-1));
        // The number of modules depends on function boundaries.
        const listing=screen().split('osplit ').at(-1);
        assert.ok(!listing.includes('osplit:'),listing);
        const count=(listing.match(/\d\d\.o \d+ bytes/g)||[]).length;
        assert.ok(count>0,listing);
        const pieces=Array.from({length:count},(_,i)=>unit[0]+'0'+i+'.o');
        await until('cd /','');
        await until('bld -o '+unit+' -g /usr/src/pcc/'+unit+'.gl '+pieces.join(' ')+' -lc','BANKS '+count);
        await until('ls -l /'+unit,'/'+unit);
        await until('cat /tmp/.pcc.i','NO FILE');
        await until('fsck','FSCK OK');
        if(process.env.STAGE_IMAGE)
            fs.writeFileSync(process.env.STAGE_IMAGE, Buffer.from((await sp.getBinary(1)).data));
        console.log('SPLIT PASS',unit);
        return null;
    }
    if(process.env.SELF_TEST){
        // A diagnostic is evidence of a failed build, not a passing test.
        const missing=[];
        await until('cd /usr/src/pcc','');
        for(const unit of ['front','back']){
            await until('pcc -c -o /tmp/'+unit+'.o '+unit+'.c','');
            const result=screen().split('\n').slice(-3).join('\n');
            console.log(result);
            if(!result.includes('OBJECT BYTES'))missing.push(unit);
            await until('cat /tmp/.pcc.i','NO FILE');
        }
        await until('cd /tmp','');
        await until('pcc -o check /usr/src/pcc/test.c','OBJECT BYTES');
        await until('check','\nE');
        if(missing.length)throw Error('Native objects missing: '+missing.join(', '));
        console.log('Both objects built. Linking and second generation still required.');
        return null;
    }
    if(process.env.PCC_TEST){
        await until('write a.c \'main(){puts("NATIVE153");}\'','SAVED');
        await until('pcc -S a.c','');
        await until('head a.s','.globl _main');
        await until('pcc -o prog a.c','OBJECT BYTES');
        await until('prog','\nNATIVE153\n');
        await until('write t.c \'twice(x) int x; {return x+x;} main(){putchar(twice(33));}\'','SAVED');
        await until('pcc -c t.c','OBJECT BYTES');
        await until('ld -o twice /lib/crt0.o t.o -lc','');
        await until('twice','\nB');
        await until('fsck','FSCK OK');
        await until('pcc -o sync7 /usr/src/sync.c','OBJECT BYTES');
        await until('sync7 && echo SYNC7OK','\nSYNC7OK\n');
        await until("write m.c 'f(n) int n; {while(n-3)n=n-1;if(n)return n*23;else return 0;} main(){putchar(f(6));}'","SAVED");
        await until("pcc -o mul m.c","OBJECT BYTES");
        await until("mul","\nE");
        console.log('PCC PASS');return null;
    }
    if(process.env.LINE_TEST){
        for(const mode of ['sh','bash']){
            await until(mode,'');
            await until('echo ONE','\nONE\n');
            await until('echo TWO','\nTWO\n');
            await until('\x10\x10\x0e!','\nTWO!\n');
            await until('echo draft\x0b\x0a!','\ndraft!\n');
            await until('abc\x01echo \x05d\x02Z\x06!','\nabcZd!\n');
            await until('echo foz\x02\x04o','\nfoo\n');
            await until('echo foo bar\x17baz','\nfoo baz\n');
            await until('echo '+'x'.repeat(90)+'\x01\x05end','end\n');
            await until('history','echo foo baz');
            await until('history -c','');
            await until('\x10echo EMPTY','\nEMPTY\n');
        }
        console.log('LINE PASS');return null;
    }
    if(process.env.BUILD_TEST){
        await until("write sec.s '.text lda value jsr $0300 jmp $0306 .data value: .byte 81 .bss buf: .space 2048'","SAVED");
        await until("as -o sec.o sec.s","OBJECT BYTES 2058");
        await until("ld -o sect sec.o","");
        await until("sect","\nQ");
        await until("write big.s '.space 3000'","SAVED");
        await until("as -o big.o big.s","OBJECT BYTES 3000");
        await until("write a.s '.globl _main'","SAVED");
        await until("append a.s '.extern _puts'","");
        await until("append a.s '_main: lda #<msg'","");
        await until("append a.s 'ldx #>msg'","");
        await until("append a.s 'jsr _puts'","");
        await until("append a.s rts","");
        await until('append a.s \'msg: .asciz "NATIVE-LINK"\'',"");
        await until('as -o a.o a.s','OBJECT BYTES');
        await until('nm a.o','U _puts');
        await until('ld -o demo /lib/crt0.o a.o -lc','');
        await until('demo','NATIVE-LINK');
        await until('size -A demo','text data bss');
        await until('strip demo','');
        await until('demo','NATIVE-LINK');
        await until('write spin.s \'lda #65 jsr $0300\'','SAVED');
        await until('as spin.s spin','NATIVE BYTES');
        await until('spin','\nA');
        console.log('ASM PASS');return null;
    }
    if(process.env.C_TEST){
        await until("write t.c '#define V 41'","SAVED");
        await until('append t.c \'int main(){printf("VALUE=%d\\n",V+1);return 0;}\'','');
        await until('cpp t.c','41+1');
        await until('c4 -o prog t.c','');
        await until('prog','VALUE=42');
        await until('c4 -S t.c','');
        await until('head t.s','.c65');
        await until('c4 -c t.c','OBJECT BYTES');
        await until('nm t.o','T main');
        await until('c4 -o linked t.o','');
        await until('linked','VALUE=42');
        await until('write f.c \'int twice(int x){return x+x;}\'','SAVED');
        await until('write g.c \'int main(){printf("RESULT=%d\\n",twice(21));return 0;}\'','SAVED');
        await until('c4 -c f.c','OBJECT BYTES');
        await until('c4 -c g.c','OBJECT BYTES');
        await until('ar rcs funcs.a f.o','');
        await until('ld -o total g.o funcs.a','');
        await until('total','RESULT=42');
        await until('fsck','FSCK OK');
        console.log('C PASS');return null;
    }
    if(process.env.VIDEO_TEST){
        let writes=0;
        for(const ram of [main,banks[0]]){
            const store=ram.write.bind(ram);
            ram.write=(page,off,value)=>{
                if(page>=4&&page<8)writes++;
                store(page,off,value);
            };
        }
        // Attendre que le clavier soit demandé après le dessin.
        async function send(s){
            reads=0;
            keys.push(...Buffer.from(s));
            for(let i=0;i<12000;i++){
                for(let j=0;j<2000;j++)step();
                if(!keys.length&&reads>4)return;
                await tick();
            }
            throw Error(screen());
        }
        await send('vi /tmp/paint\ri');
        assert.ok(screen().includes('-- INSERT --'),screen());
        writes=0;
        await send('A');
        console.log('insert writes',writes);
        assert.equal(writes,5); // lettre, curseur et indicateur [+]
        await send('B');
        writes=0;await send('C');assert.equal(writes,2);
        await send('\rDEF\x1b');
        assert.equal(banks[0].read(4,0x81),0x20); // F masqué
        assert.ok(screen().startsWith('ABC\nDE'),screen());
        writes=0;
        await send('h');
        console.log('cursor writes',writes);
        assert.equal(writes,2);
        assert.equal(banks[0].read(4,0x81),0xc6); // F restauré
        assert.equal(main.read(4,0x80),0x20);
        await until(':wq','VI EXIT');
        await until('cat /tmp/paint','ABC\nDEF');
        await send('top 1\r');
        assert.ok(screen().includes('PID PPID'),screen());
        writes=0;
        for(let i=0;i<450;i++){
            for(let j=0;j<2000;j++)step();
            await tick();
        }
        console.log('top refresh writes',writes);
        assert.ok(writes>0&&writes<450,screen());
        await send('v');
        assert.ok(screen().includes('Context blocks'),screen());
        assert.ok(screen().includes('q quit'),screen());
        keys.push(113);await until('','Context blocks');
        await until('vmstat 1 2','Delta read');
        assert.equal(screen().split('Context blocks').length,2,screen());
        await until('sysctl kern.osrelease','kern.osrelease: 0.27.40');
        console.log('VIDEO PASS',nb);return null;
    }
    if(process.env.YIELD_TEST){
        // Le compteur des restaurations est dans la zone système de Clock.
        const passes=()=>main.read(3,0xd0)+256*main.read(3,0xd1);
        await until('start sigwatch','READY');
        let n=passes();
        await until('find /bin -name vi -print','/bin/vi');
        assert.ok(passes()>n);n=passes();
        await until('ls /bin','find');
        assert.ok(passes()>n);n=passes();
        // Envoyer les touches seulement après une véritable reprise de vi.
        keys.push(...Buffer.from('vi /tmp/co\r'));
        for(let i=0;i<10000&&passes()===n;i++){
            for(let j=0;j<2000;j++)step();
            await tick();
        }
        assert.ok(passes()>n,'vi did not resume');
        keys.push(...Buffer.from('iTEST-COOP\x1b:wq\r'));
        await until('','VI EXIT');
        await until('killall -USR1 sigwatch','SIGUSR1 OK');
        await until('cat /tmp/co','TEST-COOP');
        await until('fsck','FSCK OK');
        console.log('COOP PASS',nb,passes());return null;
    }
    if(process.env.DOUBLE_TEST){
        for(const [name,out] of [["local","6 0 8"],["overlay","8 8 3 16392"],["calls","21 3 24"],["alias","2 1 2 20000"],["precision","8 8 1 9 1 -6"]]){
            await until("pcc -o trial /usr/src/pcc/"+name+".c","OBJECT BYTES");
            await until("trial","\n"+out);
            await until("rm trial","REMOVED");
        }
        console.log("DOUBLE PASS",nb);return null;
    }
    if(process.env.TYPES_TEST){
        await until('pcc -o macro /usr/src/pcc/macro.c','OBJECT BYTES');
        await until('macro','MACRO 49');
        await until('pcc -o real /usr/src/pcc/real.c','OBJECT BYTES');
        await until('real','4 15 -6 9 4');
        await until('pcc -o wide /usr/src/pcc/wide.c','OBJECT BYTES');
        await until('wide','4 1 210 9');
        await until("pcc -o types /usr/src/pcc/types.c","OBJECT BYTES");
        await until("types","20000 3 30000 1 2 2 4");
        await until('pcc -o bits /usr/src/pcc/bits.c','OBJECT BYTES');
        await until('bits','2 6 400 14');
        console.log('TYPES PASS');return null;
    }
    if(process.env.MANY_TEST){
        for(let i=0;i<14;i++){
            const command=i?'append':'write';
            await until(command+" huge.c 'f"+i+"(n) int n; {int x;x=n+1;return x;}'","SAVED");
        }
        await until("append huge.c 'main(){putchar(f13(f0(63)));}'","SAVED");
        await until("pcc -o many huge.c","OBJECT BYTES");
        await until('many','\nA');
        await until('fsck','FSCK OK');
        console.log('TREES PASS',nb);return null;
    }
    if(process.env.EOF_TEST){
        await until('echo $$','\n8\n');
        await until('echo aXb\x02\x02\x04','\nab\n');
        await until('bash','bash$');
        await until('\x04','# _');
        if(!screen().endsWith('# _'))throw Error(screen());
        await until('echo $$','\n8\n');
        await until('sleep 240 &','');
        const child=Number(screen().split('\n').at(-2));
        await until('\x04','# _');
        await until('echo $$','');
        const fresh=Number(screen().split('\n').at(-2));
        console.log('old 8 child',child,'new',fresh);
        assert.ok(fresh>8&&fresh!==child);
        await until('ps',fresh+' 1 WAIT 2 sh');
        assert.ok(screen().includes(child+' 1 WAIT'),screen());
        await until('killall sleep','');
        await until('exit','');
        await until('echo $$','');
        assert.ok(Number(screen().split('\n').at(-2))>fresh);
        console.log('EOF PASS');return null;
    }
    if(process.env.PID_TEST){
        await until('ps','1 0 WAIT');
        await until('cat /etc/motd','Welcome to 2.65BSD');
        await until('cat /motd','NO FILE');
        // Positionner le compteur juste avant la limite et conserver 8 et 9 occupés.
        main.write(2,0xa0,7);
        await until('sleep 240 &','\n9\n');
        main.write(2,0xa0,253);
        await until('sleep 230 &','\n254\n');
        await until('sleep 220 &','\n10\n');
        await until('jobs','254 8 WAIT');
        await until('kill -STOP 254','');
        await until('jobs','254 8 STOP');
        await until('echo $$ $!','\n8 10\n');
        await until('killall sleep','');
        await until('jobs','No scheduled tasks');
        await until('fsck','FSCK OK');
        // Le premier fils de proctest aura 254. Vérifier fork et wait.
        main.write(2,0xa0,252);
        await until('run proctest','\nOK\n');
        assert.equal(main.read(3,0x7a),253);
        await until('mem',nb+' AUX BANKS');
        await until('ticks','IRQ ');
        await until('clear','');
        await until('exit','');
        await until('ps',' 1 WAIT 2 sh');
        console.log('PID PASS',nb);return null;
    }
    if(process.env.JOBS_TEST){
        const banner='2.65BSD 0.27.40 APPLE2E 65C02';
        // A full card inventory can scroll the banner past row zero.
        const inventory=screen().split('Welcome to 2.65BSD')[0].trim();
        assert.ok(inventory.startsWith('Cards: last scan') ||
                  inventory.startsWith(banner+'\nCards: last scan'),screen());
        const initial=inventory.slice(inventory.indexOf('Cards: last scan'));
        console.log(screen());
        await until('cards',initial);
        // /etc/rc can launch commands before the first prompt.
        const shellPid=main.read(3,0xcd);
        const first=main.read(2,0xa0)+1, next=first+1;
        await until('sleep 220 &','\n'+first+'\n');
        await until('sleep 200 &','\n'+next+'\n');
        await until('jobs',next+' '+shellPid+' WAIT');
        assert.ok(screen().includes(first+' '+shellPid+' WAIT'));
        console.log(screen());
        await until('echo ONE TWO | wc','1 2 8');
        await until('echo ok > /tmp/msg','');
        await until('cp /tmp/msg /tmp/msg2','');
        await until('cp /tmp/msg /tmp/msg2','FILE ERROR');
        await until('size /tmp/msg2','\n3\n');
        await until('less /tmp/msg2','\nok\n');
        await until('kill -STOP '+first,'');
        await until('jobs',first+' '+shellPid+' STOP');
        await until('bg '+first,'');
        await until('jobs',next+' '+shellPid+' WAIT');
        await until('kill -TERM -'+first,'');
        await until('jobs',next+' '+shellPid+' WAIT');
        assert(!screen().split('# jobs').at(-1).includes(first+' '+shellPid+' WAIT'));
        await until('killall sleep','');
        await until('jobs','No scheduled tasks');
        await until('sleep 1 &','');
        await until('wait','');
        await until('jobs','No scheduled tasks');
        await until('echo ABC | tr A-Z a-z','\nabc\n');
        await until('pwd','\n/\n');
        await until('fsck','FSCK OK');
        console.log('JOBS PASS',nb,'aux banks');
        return null;
    }
    if(process.env.EVENT_TEST){
        await until('cards','Timer: ');
        console.log(screen());
        assert.equal(cpu.read(0x2ed),Number(process.env.EVENT_TEST));
        if(process.env.PHASOR_MODE){
            if(process.env.EVENT_TEST==='2'){
                assert.equal(cpu.read(0x2ef),mb);
                assert.equal(period,7990);
                assert.ok(screen().includes('Timer: '+(nativePhasor?'Phasor native':'Mockingboard/Phasor')+' slot '+mb+' IRQ 128 Hz'));
                await until('produce | consume','STREAM OK');
                await until('systat -irq -1',nativePhasor?'Timer Phasor native':'Timer Mockingboard/Phasor');
                await until('dmesg',nativePhasor?'Phasor native slot ':'Mockingboard/Phasor slot ');
                assert.ok(samples>5);
                console.log('Verified IRQ returns',samples);
            }else{
                assert.equal(via[14]&64,0);
                assert.equal(via[11],0);
            }
            return null;
        }
        if(cpu.read(0x2ed)){
            await until("write spin.s 'jmp $8000'","SAVED");
            await until('as spin.s spin','NATIVE BYTES');
            await until('spin &','\n8\n');
            await until('kill -17 8; jobs','STOP');
            await until('kill -9 8; echo killed','\nkilled\n');
            assert.ok(loops>1000,"preemption loop not reached");
            console.log('JMP $8000 iterations',loops);
            await until('date',model==='none'?'clock unavailable':'UTC');
            await until('uptime','load averages:');
            await until('benchmark -i','Estimated short IRQ');
            await until('systat -irq -1','Timer ');
            console.log(screen());
            assert.ok(samples>5);
            if(cpu.read(0x2ed)===4){
                assert.equal(hz,Number(process.env.MOUSE_HZ||60));
                const word=a=>cpu.read(a)+256*cpu.read(a+1)+65536*cpu.read(a+2)+16777216*cpu.read(a+3);
                const n=word(0x3e6);
                assert.ok(n>hz*2);
                assert.equal(cpu.read(0x3ee),(n*1024)%hz);
                const snap=word(0x3ea);
                const units=word(0x36e)+word(0x372)+word(0x376);
                assert.equal(units,Math.floor(snap*1024/hz));
                console.log('VBL fraction OK',hz,n,'snapshot',snap,'units',units);
            }
            // Une IRQ étrangère ne doit pas faire avancer le timer.
            const before=cpu.read(0x2fa);
            for(let i=0;i<10000&&cpu.read(0x2fa)===before;i++){
                if(i%100===0)cpu.irq();
                step();
            }
            assert.notEqual(cpu.read(0x2fa),before);
            console.log('Foreign IRQ filtered');
            console.log('IRQ short returns',samples,'mean cycles',(cycles/samples).toFixed(2));
        }
        return null;
    }
    if(process.argv.includes('--console')) {
        if(process.stdin.isTTY && process.stdout.isTTY) {
            await require('./terminal.cjs')(cpu,keys,screen,sp,blocks,step);
            return null;
        }
        return {until,screen};
    }
    if(quick==='readonly'||quick==='discard') {
        await until('diskcheck',quick==='readonly'?'$2B WRITE PROTECTED':'$FE VERIFY FAILED');
        await until('diskerr','LOCKED RO');
        await until('write /tmp/x hello','WRITE ERROR');
        await until('cat /tmp/x','NO FILE');
        console.log('FAULT PASS',quick);return;
    }
    if(quick==='prodos'){
        await until('mount -t prodos hd2','ProDOS /pro RO');
        await until('mount','prodos /pro ro');
        await until('ls -la /pro','HELLO');
        await until('df -hi','/dev/hd2');
        await until('ls -l /dev','hd2');
        await until('df','FREE 48 /pro');
        await until('cd /pro/sub; cat INNER','NESTED');
        await until('cd ..; pwd','\n/pro\n');
        await until('cd /; cp /pro/hello /tmp/frompro','');
        await until('cat /tmp/frompro','PRODOSOK');
        await until('cat /pro/hello','PRODOSOK');
        await until('cat /pro/LONG','SAPLING!');
        await until('cat /pro/tree','TREEFILE');
        await until('mount prodos umount','ProDOS OFF');
        await until('mkdir /mnt','');
        await until('mount -t prodos /dev/hd2 /mnt','ProDOS /mnt RO');
        await until('cd /mnt; pwd','/mnt');
        await until('cat hello','PRODOSOK');
        await until('umount /mnt','device busy');
        await until('cd ..; pwd','\n/\n');
        await until('write /mnt/hello no','WRITE ERROR');
        await until('umount /mnt','unmounted');
        await until('mkdir /mnt/p','');
        await until('mount -t prodos /dev/hd2 /mnt/p','ProDOS /mnt/p RO');
        await until('cd /mnt; ls -la p','HELLO');
        await until('cd p; cat ./hello','PRODOSOK');
        await until('cd ..; pwd','/mnt');
        await until('umount /mnt/p','unmounted');
        console.log('PRODOS PASS');return;
    }
    if(quick==='both'){
        await until('ifconfig','W5100 SLOT 3');
        assert.equal(cs.sent.length,0);
        console.log('W5100 PRIORITY PASS');return;
    }
    if(quick==='crystal'){
        assert.ok(screen().includes('CS8900A SLOT 5'),screen());
        await until('ifconfig 192.168.65.2','cs0 CS8900A slot 5 inet 192.168.65.2');
        await until('ping 192.168.65.1','ICMP echo reply');
        await until('udp 192.168.65.1 9000 hello','\nhello\n');
        await until('tcp 192.168.65.1 9001 world','\nworld\n');
        assert.ok(!screen().includes('no valid reply'),screen());
        await until('netstat','CS8900A slot 5');
        assert.deepEqual(cs.sent,['arp','icmp','arp','udp','arp','tcp2','tcp16','tcp24','tcp17']);
        console.log('CS8900A PASS',cs.sent);return;
    }
    if(quick==='filters'){
        await until('write /tmp/a abcd','SAVED');
        await until('cat /tmp/a | tr a-z A-Z','\nABCD\n');
        await until('cat /tmp/a | rev','\ndcba\n');
        await until('cat /tmp/a | grep xyz || echo MISS','\nMISS\n');
        await until('cat /tmp/a | grep abc && echo MATCH','\nMATCH\n');
        await until('cat /tmp/a | wc -c','\n5\n');
        await until('swap ','BANK ');
        const m=screen().match(/BANK (\d+) BLOCKS (\d+) RELOC (\d+)/);
        assert.ok(m);
        console.log(m[0]);
        if(nb>=3)assert.ok(+m[1]>0 && +m[3]>=10);
        console.log('FILTERS PASS',nb);return;
    }
    if(quick==='pipes'){
        await until('ls -l /bin | wc -l','\n107\n');
        await until('ls -l /bin | grep write','- write');
        await until('clear','');
        await until('ls -l /bin | tee /tmp/list | wc -l','\n107\n');
        await until('wc -l /tmp/list','\n107\n');
        assert.equal(screen().split('\n').at(-2).trim(),'107');
        await until('ls -l /bin > /tmp/ref','');
        await until('cmp /tmp/list /tmp/ref && echo SAME','\nSAME\n');
        await until('clear','');
        await until('ls -l /bin | more | wc -l','\n107\n');
        await until('mkfile /tmp/big 96','49152');
        await until('cat /tmp/big | wc -c','\n49152\n');
        await until('cat /tmp/list | head && echo CLOSED','\nCLOSED\n');
        await until('clear','');
        await until('cat /tmp/list | grep write','- write');
        await until('cat /tmp/list | grep xyzxyz || echo MISS','\nMISS\n');
        await until('more /tmp/big | wc -l','cannot make pipe');
        await until('echo ok | wc -l','\n1\n');
        console.log('LONG PIPES PASS',nb);return;
    }
    if(quick==='v11'){
        const limit=Math.max(4,Math.min(64,nb));
        await until('sysctl kern.maxproc','kern.maxproc: '+limit);
        await until('ls /usr/bin','proctest');
        await until('run proctest','\nOK\n');
        await until('swap ','RAM ');
        await until('clear','');
        await until('ls -l /bin | less\r    ','write');
        await until('clear','');
        await until('ls -l /bin | more\rq','append');
        assert.ok(!screen().includes(' write'));
        await until('/bin/dhcp','W5100 ABSENT');
        console.log('PROCESS AND PAGER PASS',nb);return;
    }
    if(quick==='utils'){
        await until('df -h','MiB');
        await until('mkdir /tmp/u; write /tmp/u/a Bonjour','SAVED');
        await until('ln /tmp/u/a /tmp/u/b','');
        await until('du -s /tmp/u','2 /tmp/u');
        await until('du -a /tmp/u','1 /tmp/u/a');
        await until('less /tmp/u/b','\nBonjour\n');
        await until('echo PAGED | more','\nPAGED\n');
        await until('more /tmp/u/a > /tmp/output; cat /tmp/output','\nBonjour\n');
        const batch='for i in 1 2 3 4 5 6 7 8 9 0; do append /tmp/book line$i; done';
        for(let i=0;i<3;i++)await until(batch,'SAVED');
        await until('append /tmp/book LASTPAGE','SAVED');
        await until('more /tmp/book\r ','LASTPAGE');
        await until('less /tmp/book\rq','line1');
        await until('sync && echo SYNCED','\nSYNCED\n');
        seen.clear();
        await until('/bin/reboot','Cards: last scan');
        assert.ok(seen.has(0x801)&&seen.has(0x1000),'did not boot from disk');
        await until('cat /tmp/u/b','\nBonjour\n');
        await until('fsck','FSCK OK');
        console.log('UTILITIES REBOOT PASS');return;
    }
    if(quick==='large'){
        await until('append /tmp/big ABC','SAVED');
        await until('size /tmp/big','8459268');
        const raw=Buffer.alloc(blocks*512);
        for(let i=0;i<blocks;i++) raw.set(await sp.disks[1].read(i),512*i);
        fs.writeFileSync('out/triple.po',raw);
        console.log('TRIPLE PASS');return;
    }
    if(quick==='toolchain'){
        await until("cd /tmp","");
        await until("echo '#include <stdio.h>' > t.c","");
        await until("echo 'f(x) int x; {return x*2;}' >> t.c","");
        await until("echo 'int main(){printf(\"value=%d\\n\",f(21));return 0;}' >> t.c","");
        await until("echo 'all: prog ; ./prog' > Makefile","");
        await until("echo 'prog: t.c ; $(CC) -o $@ $<' >> Makefile","");
        await until("make -n","cc -o prog t.c");
        await until("make","value=42");
        await until("nm prog"," T main");
        await until("find /tmp -name prog -ls","/tmp/prog");
        await until("ar r pack.a prog t.c","");
        await until("ar d pack.a t.c","");
        await until("nm pack.a"," T main");
        await until("tar cf pack.tar prog t.c","");
        await until("tar tvf pack.tar","t.c");
        await until("mkdir sub","");
        await until("cd sub","");
        await until("tar xf ../pack.tar","");
        await until("cmp t.c ../t.c && echo RESTORED","RESTORED");
        await until("./prog","value=42");
        await until("mkdir second","");
        await until("cd second","");
        await until("ar x ../../pack.a","");
        await until("./prog","value=42");
        await until("qweqweqwe","qweqweqwe: not found");
        await until("trap hi TERM","trap: bad trap");
        await until("set -z","set: bad option(s)");
        await until("shift","shift: cannot shift");
        await until("if then","unexpected");
        await until("sh /missing","/missing: cannot open");
        await until("echo $?","\n1\n");
        await until("cd /tmp","");
        await until("v=parent; (v=child); echo $v","\nparent\n");
        await until("fsck","FSCK OK");
        const raw=Buffer.alloc(blocks*512);
        for(let i=0;i<blocks;i++) raw.set(await sp.disks[1].read(i),512*i);
        fs.writeFileSync('out/tools'+nb+'.po',raw);
        console.log('TOOLCHAIN PASS',nb);return;
    }
    if(quick==='release'){
        await until('echo $0 $SHELL','/bin/sh /bin/sh');
        await until('bash','bash$');
        await until('echo $0','/bin/bash');
        await until('sh','# _');
        async function counts(options='-i'){
            await until('df '+options,'IUsed');
            // The AUX pool follows the root filesystem on 128 KiB.
            const row=screen().split('\n').reverse().find(line=>line.trim().startsWith('/dev/hd1 '));
            assert.ok(row,screen());
            const fields=row.trim().split(/\s+/);
            assert.equal(fields.at(-1),'/');
            return fields.slice(-5,-2).map(Number);
        }
        const original=await counts();
        const [total,used,free]=original;
        assert.equal(total,8192);
        assert.equal(used+free,total);
        await until('write /tmp/ifile hello','SAVED');
        await until('sum /tmp/ifile','36979');
        assert.deepEqual(await counts('-hi'),[total,used+1,free-1]);
        await until('rm /tmp/ifile','REMOVED');
        assert.deepEqual(await counts('-i -h'),original);
        assert.deepEqual(await counts('-ih'),original);
        await until('df -z','usage: df');
        await until('benchmark','Benchmark complete');
        console.log(screen());
        await until('time','usage: time');
        await until('time /bin/wc /etc/motd','real ');
        await until('time /bin/ls -la /tmp','real ');
        await until('time ps','real ');
        if(tm&&!process.env.NOIRQ){
            const samples=[...screen().matchAll(/real (\d+)ms +user (\d+)ms +sys (\d+)ms/g)];
            assert.ok(samples.length>=2);
            for(const [,wall,user,sys] of samples)assert.ok(+user + +sys <= +wall);
        }
        assert.ok(!screen().includes('EXEC ERROR'));
        await until('/bin/sh -c \'echo V7-OK\'','V7-OK');
        await until('nice -n 5 /usr/bin/hello','HELLO FROM DISK');
        await until('sigwatch &','READY');
        await until('renice 5 $!','Quantum 54');
        await until('kill -USR1 $!; wait','SIGUSR1 OK');
        await until('fsck','FSCK OK');
        console.log('RELEASE PASS');return;
    }
    if(quick==='monitor'){
        await until('sysctl hw.physmem','hw.physmem: '+(nb+1)*65536);
        await until('sysctl -a','net.txbytes:');
        await until('free','Physical KiB '+(nb+1)*64);
        await until('uptime','uptime N/A');
        await until('date','clock unavailable');
        await until('dmesg','V7 mounted /dev/hd1');
        assert.ok(!screen().includes('W5100 slot 0'));
        await until('vmstat','Context blocks');
        await until('iostat','Disk reads');
        await until('netstat -an','RX bytes');
        await until('systat -banks -1','block copies');
        await until('systat -irq -1','Timer ');
        await until('systat -malloc -1','LC tables B');
        await until('top -b','PID PPID');
        await until('systat -vmstat\rpq','PID PPID');
        await until('vmstat 1 2','Delta read');
        await until('sigwatch &','READY');
        await until('/bin/ps aux',' 8 RUN');
        await until('ps -s','H-USR1');
        await until('systat -vmstat 1 2','Delta read');
        await until('kill -USR1 $!; wait','SIGUSR1 OK');
        await until('dmesg','signal 30');
        console.log('MONITOR PASS',nb);return;
    }
    if(quick==='bash'||quick==='bash205'){
        const modern=quick==='bash205';
        const shell=modern?'bash-2.05b':'bash';
        const version=modern?'2.05b':'1.14.7';
        await until('/bin/bash-1.14.7 --version','GNU bash 1.14.7');
        await until('/bin/'+shell+' --version','GNU bash '+version+' - BSD65 partial port');
        await until('x=parent','');
        await until(shell+" -c 'x=child; cd /tmp; echo $x; pwd'","\nchild\n/tmp\n");
        await until('echo $x; pwd','\nparent\n/\n');
        await until(shell+" -c 'if false; then echo NO; elif true; then echo YES; fi'","\nYES\n");
        await until(shell+" -c 'case xyz in x*) echo CASE_OK ;; *) echo NO ;; esac'","\nCASE_OK\n");
        await until(shell+" -c '! false && echo BANG_OK'","\nBANG_OK\n");
        await until(shell+" -c 'i=0; while [ $i -lt 3 ]; do i=$(($i+1)); done; echo $i'","\n3\n");
        await until(shell,'bash$ _');
        await until('echo $BASH_VERSION','\n'+version+'-bsd65\n');
        if(modern){
            await until('echo $0','/bin/bash-2.05b');
            await until('a[2]=two; a[45]=remote','');
            await until('echo ${a[2]} ${a[45]} ${#a[45]}','\ntwo remote 6\n');
            await until('p=aa/bb/cc','');
            await until('echo ${p#*/} ${p##*/} ${p%/*} ${p%%/*}','\nbb/cc cc aa/bb aa\n');
            await until('echo $p','\naa/bb/cc\n');
            await until('[[ $p == aa* ]] && echo MATCH','\nMATCH\n');
            await until('[[ $p != aa* ]] || echo NEG','\nNEG\n');
            await until('if [[ $p == zz* ]]; then echo BAD; else echo MISS; fi','\nMISS\n');
            await until('i=0; until [ $i -eq 2 ]; do i=$(($i+1)); done; echo $i','\n2\n');
            await until('while true; do echo ONCE; break; done','\nONCE\n');
            await until('for i in ; do echo WRONG; done; echo EMPTY_OK','\nEMPTY_OK\n');
        }
        await until('help for','for NAME [in WORDS ... ;] do COMMANDS; done');
        await until("alias ll='ls -FC'",'');
        await until('ll /usr','include/');
        await until('unalias ll','');
        await until('echo a{1,2}{x,y}','\na1x a1y a2x a2y\n');
        await until('echo "{x,y}"','\n{x,y}\n');
        await until('x=abcde; echo ${#x}','\n5\n');
        await until('hi() { echo hello $1 $2; }','');
        await until('for x in pre{a,b}; do hi $x friend; done','\nhello prea friend\nhello preb friend\n');
        await until('function ok { echo OKFUNC; }','');
        await until('ok','\nOKFUNC\n');
        await until('echo abc | tr a-z A-Z > /tmp/upper; cat /tmp/upper','\nABC\n');
        await until("echo 'int main(){printf(\"C82\\n\");return 0;}' > /tmp/b.c",'');
        await until('cc -o /tmp/b /tmp/b.c','');
        await until('/tmp/b','\nC82\n');
        await until('echo $(cat /tmp/upper)','\nABC\n');
        await until('if then','bash: syntax error');
        await until('cd /tmp; echo alive','\nalive\n');
        await until('exit','# _');
        await until('echo $x; pwd','\nparent\n/\n');
        await until('echo ${BASH_VERSION-unset}','\nunset\n');
        await until("echo 'g() { echo arg:$1; }' > /tmp/s",'');
        for(const row of ['g pass','if test 1 -eq 1','then','echo outer:$1','fi'])
            await until("echo '"+row+"' >> /tmp/s",'');
        await until(shell+' /tmp/s Jean','\narg:pass\nouter:Jean\n');
        await until('fsck','FSCK OK');
        console.log('BASH PORT PASS',nb);return;
    }
    if(quick==='find'){
        await until('/bin/fsck','FSCK OK');
        await until('/bin/pwd','\n/\n');
        await until('mkdir /tmp/a; mkdir /tmp/a/b; write /tmp/a/b/one.c alpha','SAVED');
        await until('write /tmp/a/two.h beta','SAVED');
        await until("find /tmp -name '*.c' -print",'\n/tmp/a/b/one.c\n');
        await until("find /tmp -type d | wc -l",'\n3\n');
        await until("/bin/find /tmp -type f -a -size +0 -print | wc -l",'\n2\n');
        await until("find /tmp ! -type d -perm 644 -links 1 | wc -l",'\n2\n');
        await until("find /tmp -name 'o?e.[ch]' -print",'\n/tmp/a/b/one.c\n');
        await until("find /usr /tmp -name '*.h' -o -name '*.c' | wc -l",'\n4\n');
        await until("find /tmp '(' -name '*.h' -o -name '*.c' ')' -print | wc -l",'\n2\n');
        await until("find /bin -name fsck -type f -perm -111 -print",'\n/bin/fsck\n');
        await until("find /tmp -type",'find: missing argument');
        await until("find /absent -print",'cannot stat');
        await until('/bin/ed /tmp/edtest\ra\rED081\r.\rw\rq','\n6\n');
        await until('/bin/cat /tmp/edtest','\nED081\n');
        await until('/bin/vi /tmp/vi081\riEXTERNAL\x1b:wq','VI EXIT');
        await until('cat /tmp/vi081','\nEXTERNAL\n');
        await until('fsck','FSCK OK');
        console.log('FIND AND EXTERNAL PROGRAMS PASS',nb);return;
    }
    if(quick==='dev'){
        await until('ls -la /tmp','drwxr-xr-x');
        await until('ls -FC /bin','cc*');
        assert.ok(screen().includes('ls*'));
        await until('ls -F /','bin/');
        await until('test -x /bin/cc -a 7 -gt 3 && echo GNU_OK','\nGNU_OK\n');
        await until('echo "#include <stdio.h>" > /tmp/t.c','');
        await until("echo 'int main(void){puts(\"HelloC\");return 0;}' >> /tmp/t.c",'');
        await until('c4 -b -o /tmp/hello /tmp/t.c','');
        await until('/tmp/hello','\nHelloC\n');
        await until('c4 -b -o /tmp/hello /tmp/t.c','output exists');
        await until('echo "int main( {" > /tmp/bad.c','');
        await until('c4 /tmp/bad.c','bad parameter');
        await until('echo "#include <stdlib.h>" > /tmp/u.c','');
        await until("echo 'int main(){printf(\"abs=%d\",abs(-16));return 0;}' >> /tmp/u.c",'');
        await until('c4 /tmp/u.c','');
        await until('./a.out','\nabs=16');
        await until('cat /tmp/t.c /tmp/u.c | wc -l','\n4\n');
        await until('cp /tmp/hello /ram/obj','');
        await until('wc -c /ram/obj','\n1056');
        await until('cmp /tmp/hello /ram/obj && echo MULTIBLOCK','\nMULTIBLOCK\n');
        await until('fsck','FSCK OK');
        console.log('DEV PASS',nb);return;
    }
    if(quick==='clock') {
        if(process.env.NOIRQ){
            await until('date','2024-03-01');
            await until('sysctl kern.uptime','kern.uptime:');
            const before=Number(screen().split('kern.uptime: ').pop().split('\n')[0]);
            await until('sleep 2','');
            await until('sysctl kern.uptime','kern.uptime:');
            const after=Number(screen().split('kern.uptime: ').pop().split('\n')[0]);
            assert.ok(after>=before+2);
            await until('uptime','RTC polling');
            await until('systat -vmstat -1','load averages:');
            await until('write /tmp/dated hello','SAVED');
            await until('ls -l /tmp/dated','2024-03-01');
            console.log('NO IRQ FALLBACK PASS');return;
        }
        await until('date','2024-');
        await until('sleep 2','');
        await until('date','2024-03-01');
        await until('write /tmp/dated hello','SAVED');
        await until('ls -l /tmp/dated','2024-03-01 00:');
        await until('clocktest','TIME SLEEP SIGALRM OK');
        await until('run fork','!');
        await until('ticks','IRQ ');
        await until('uptime','load averages:');
        await until('sysctl cpu','cpu.idle:');
        assert.ok(/cpu.user: [1-9]/.test(screen())&&/cpu.idle: [1-9]/.test(screen()));
        await until('systat -vmstat 1 2','Delta read');
        await until('systat -irq -1','Timer TimeMaster');
        await until('ps aux','CPU% user');
        await until('fsck','FSCK OK');
        assert.ok(irqCount>=64 && Math.abs(ack-irqCount)<=1);
        assert.equal(enabled,true);
        console.log('TM2HO PASS',irqCount,'IRQ',ack,'ACK');
        return;
    }
    if(quick==='bench'){
        // Mesure par scénario, hors démarrage. Inclure les mêmes commandes
        // d'observation dans les deux versions.
        let prior=[0,0,0,0,0];
        async function measure(cmd,expect) {
            const start=cpu.getCycles();
            auxTraffic=0; diskReads=0; diskWrites=0; bankSwitches=0;
            await until(cmd,expect);
            const cost=[cpu.getCycles()-start,auxTraffic,diskReads,diskWrites,bankSwitches];
            await until('swap ','RAM ');
            const lines=screen().split('\n');
            const basic=lines.at(-2).match(/RAM (\d+) DISK (\d+)/);
            const extra=lines.at(-3).match(/BANK (\d+) BLOCKS (\d+) RELOC (\d+)/);
            const now=[+basic[1],+basic[2],...(extra?extra.slice(1).map(Number):[0,0,0])];
            const delta=now.map((x,i)=>x-prior[i]);
            prior=now;
            console.log('METRIC',JSON.stringify({nb,cmd,cost,delta}));
            if(extra&&cmd.startsWith('pipe ')&&nb===16){
                assert.ok(delta[2]>0 && delta[4]>0 && delta[1]===0);
            }
        }
        await measure('run fork','CP!');
        await measure('run spawn','HELLO FROM DISK!');
        await measure('pipe produce /bin/wc','16 16 2048');
        await measure('run /bin/let 9+8','\n17\n');
        await measure('cat /etc/motd','Welcome to 2.65BSD');
        await measure('cat /etc/motd','Welcome to 2.65BSD');
        await until('cache','HITS ');
        await until('write /tmp/x original','SAVED');
        await until('cat /tmp/x','\noriginal\n');
        await until('write /tmp/x modified','SAVED');
        await until('cat /tmp/x','\nmodified\n');
        await until('cache off','OFF HITS');
        await until('cat /tmp/x','\nmodified\n');
        await until('pipe produce /bin/wc\r\x1a','STOPPED');
        await until('jobs','2 0 STOP');
        await until('vi /tmp/undo\riKept\x1b0xu:wq','VI EXIT');
        await until('clear; fg','16 16 2048');
        await until('cat /tmp/undo','Kept');
        console.log('BENCH PASS',nb);return;
    }
    if(quick==='limits'){
        // 63 lignes de 65 octets. Vérifier la dernière sans remplir le tube.
        const row='a:'+'x'.repeat(62);
        for(let i=0;i<7;i++)
            await until('for i in 1 2 3 4 5 6 7 8 9; do append /tmp/max '+row+'; done','SAVED');
        await until('size /tmp/max','4095');
        await until('/bin/cut -d: -f1 /tmp/max | wc','63 63 126');
        await until('append /tmp/max end','SAVED');
        await until('/bin/sort /tmp/max','FILTER LIMIT');
        await until('cat /tmp/max | wc','64 64 4099');
        await until('fsck','FSCK OK');
        console.log('LIMITS PASS');return;
    }
    if(quick==='banks'){
        await until('mem',nb+' AUX BANKS');
        await until('echo ok | tr a-z A-Z','\nOK\n');
        await until('swap ','RAM 0 DISK 0');
        await until('run fork','CP!');
        await until('swap ',' DISK 0');
        let counters=screen().split('\n').at(-2).match(/RAM (\d+) DISK (\d+)/);
        assert.ok(counters && +counters[1]>0 && +counters[2]===0);
        await until('run proctest','\nOK\n');
        await until('swap ','RAM ');
        counters=screen().split('\n').at(-2).match(/RAM (\d+) DISK (\d+)/);
        assert.ok(counters && +counters[1]>0 && +counters[2]>0);
        console.log('MIXED PASS',nb);return;
    }
    if(quick==='unix') {
        await until('uname -v','2.65BSD 0.27.40 APPLE2E');
        await until('/bin/let "2+3*4"','\n14\n');
        await until('let "12/0"','division by 0');
        await until('x=15; echo $((($x+1)*3))','\n48\n');
        await until('/bin/expr 3 + 5','\n8\n');
        await until('cc','usage: cc');
        await until("printf 'z\\na\\na\\nb\\n' > /tmp/list; sort /tmp/list | uniq","\na\nb\nz\n");
        await until('echo abc | tr a-z A-Z | rev','\nCBA\n');
        await until('echo alice:blue | cut -d: -f2','\nblue\n');
        await until('n=2; n=$(expr $n + 3); echo sum=$n','\nsum=5\n');
        await until('case green in red|green) echo COLOR;; esac','\nCOLOR\n');
        await until('set -- aa bb; shift; echo $1-$#','\nbb-1\n');
        await until('echo ${xyz:=default}-$xyz-${xyz:+yes}','\ndefault-default-yes\n');
        await until('echo first tail end >/tmp/r; read x y </tmp/r; echo $y','\ntail end\n');
        await until('touch /tmp/f1 /tmp/f2; for i in /tmp/f*; do echo =$i; done','=/tmp/f1\n=/tmp/f2');
        await until('basename /home/notes.txt .txt','\nnotes\n');
        await until('dirname /home/notes.txt','\n/home\n');
        await until("sh -c 'if [ 4 -gt 3 ]; then echo SCRIPT07; fi'",'\nSCRIPT07\n');
        await until('echo data | tee /tmp/log | wc','1 1 5');
        await until('cat /tmp/log','\ndata\n');
        await until('fsck','FSCK OK');
        await until('echo abab | sed s/a/Q/g','\nQbQb\n');
        await until('cmp /tmp/log /tmp/log && echo SAME','\nSAME\n');
        await until('wc -l /tmp/list','\n4\n');
        await until('echo "cat > /tmp/doc <<END" > /tmp/s; echo BODY >> /tmp/s','\n#');
        await until('echo END >> /tmp/s','#');
        await until('sh /tmp/s','#');
        await until('cat /tmp/doc','\nBODY\n');
        await until('{ echo A1; echo B2; }','\nA1\nB2\n');
        await until("printf 'total = %d\\n' 42",'\ntotal = 42\n');
        await until("action='echo EVAL_OK'",'#');
        await until('eval $action','\nEVAL_OK\n');
        await until('exec echo STOP; echo BAD','\nSTOP\n');
        await until('/bin/head /tmp/list','\nz\na\na\nb\n');
        await until('/bin/grep first /tmp/r','\nfirst tail end\n');
        await until('/bin/tail /tmp/r','\nfirst tail end\n');
        await until('echo "0123456789" | /bin/rev','\n9876543210\n');
        await until('echo hi | nl | wc -l','\n1\n');
        await until('tac /tmp/list','\nb\na\na\nz\n');
        await until('mkdir /tmp/d; touch /tmp/d/t; rm /tmp/d/t; rmdir /tmp/d','REMOVED');
        await until('test -d /tmp/d || echo RMDIR_OK','\nRMDIR_OK\n');
        await until('fsck','FSCK OK');
        console.log('UNIX PASS');return;
    }
    if(quick==='features') {
        await until('diskcheck','WRITE READ RESTORE OK');
        await until('write /tmp/test coucou','SAVED');
        await until('cat /tmp/test','\ncoucou\n');
        await until('write /missing/a bad','WRITE ERROR');
        await until('diskerr','V7 STAGE 1');
        await until('cache off','OFF HITS');
        await until('write /tmp/test encore','SAVED');
        await until('cat /tmp/test','\nencore\n');
        await until('if [ 2 -gt 3 ]; then echo bad; elif [ 2 -lt 3 ]; then echo good; fi','\ngood\n');
        await until('case hello in h*) echo MATCH ;; *) echo no ;; esac','\nMATCH\n');
        await until('echo $(cat /etc/motd)','\nWelcome to 2.65BSD\n');
        await until('echo /bin/h*','\n/bin/head /bin/help\n');
        await until("write t 'echo $1 $#; shift; echo $1'","SAVED");
        await until('sh t hello world','hello 2\nworld');
        await until('v=parent; (v=child; cd /tmp; echo $v); echo $v; pwd','child\nparent\n/');
        await until("write script 'for i; do'", 'SAVED');
        await until("append script 'echo $i'",'SAVED');
        await until('append script done','SAVED');
        await until('sh script First Last','First\nLast');
        await until('produce | consume','STREAM OK');
        await until("write spin.s 'jsr $0303 jmp $8000'","SAVED");
        await until('as spin.s spin','NATIVE BYTES');
        await until('spin &','');
        await until('kill -17 $!; jobs',' 8 STOP');
        await until('bg; ps',' 8 RUN');
        await until('kill -9 $!; echo killed','\nkilled\n');
        await until('spin\r\x1a','STOPPED');
        await until("trap 'echo CAUGHT' INT",'');
        await until('fg\r\x03','\nCAUGHT\n');
        await until('echo $?','\n130\n');
        await until('sigwatch &','READY');
        await until('ps',' 8 RUN');
        await until('kill -USR1 $!; wait','SIGUSR1 OK');
        await until('vi text\riRed Red\rRed\x1b:%s/Red/Blue/g\r:wq','VI EXIT');
        await until('cat text','Blue Blue\nBlue');
        await until('vi text\rggDiu\x1buu:q!','VI EXIT');
        await until('cat text','Blue Blue\nBlue');
        await until('cp text copy; mv copy out; grep Blue out | wc','2 3 15');
        await until('head out','Blue Blue\nBlue');
        await until('tail out','Blue Blue\nBlue');
        await until('echo LongTest','\nLongTest\n');
        await until('\x10','# echo LongTest\nLongTest');
        await until("for i in a b c d e f g h i j k; do append more '#"+'z'.repeat(99)+"'; done",'SAVED');
        await until('append more echo SCRIPTEND','SAVED');
        await until('sh more','\nSCRIPTEND\n');
        console.log('SHELL SIGNAL VI PASS');
        return;
    }
    if(quick==='stress') {
        const free=async()=>Buffer.from(await sp.disks[1].read(1)).readUInt16LE(420);
        const beforeMount=await free();
        await until('mount hd2','v7 /hd2 ro');
        const initial=await free();
        assert.equal(beforeMount-initial,1); // seul le répertoire V7 /hd2 est alloué

        await until('cat /hd2/etc/motd','Welcome to 2.65BSD');
        await until('write /hd2/new forbidden','WRITE ERROR');
        await until('ls /dev','null console');
        await until('echo hidden > /dev/null; echo done','done');
        await until('write /ram/test ramworks','SAVED');
        await until('cat /ram/test','\nramworks\n');
        await until('mkfile wide 142','72704');
        await until('append wide test','SAVED');
        await until('size wide','72709');
        await until('fsck','FSCK OK');
        assert.equal(initial-await free(),146);
        await until('rm wide','REMOVED');
        assert.equal(initial,await free());
        await until('mkdir /tmp/work; cd /tmp/work; pwd','\n/tmp/work\n');
        const batch='for i in 1 2 3 4 5 6 7 8 9 0; do append long '+'x'.repeat(60)+'; done';
        for(let i=0;i<10;i++) await until(batch,'SAVED');
        await until('wc long','100 100 6100');
        await until('ln long twin','');
        await until('vi long\rG0rZ:wq','VI EXIT');
        await until('tail twin','\nZ'+'x'.repeat(59));
        await until('rm twin','REMOVED');
        assert.equal(initial-await free(),14); // répertoire + 12 blocs + indirection
        await until('cd /; rmdir /tmp/work; wc /tmp/work/long','100 100 6100');
        // Nouvelle exécution de la ROM, même disque, RAM utilisateur effacée.
        for(let page=0;page<192;page++)for(let i=0;i<256;i++)main.write(page,i,0);
        active=false;mmu.reset();cpu.reset();
        await until('','Cards: last scan');
        await until('wc /tmp/work/long','100 100 6100');
        await until('tail /tmp/work/long','\nZ'+'x'.repeat(59));
        await until('rm /tmp/work/long; rmdir /tmp/work; df','V7 BLOCKS');
        assert.equal(await free(),initial);
        for(let i=0;i<5;i++) {
            const files=Array.from({length:10},(_,k)=>'f'+(10*i+k)).join(' ');
            await until('for i in '+files+'; do write /tmp/$i hello; done','SAVED');
        }
        await until('ln /tmp/f0 /tmp/link; rm /tmp/f0; cat /tmp/link','\nhello\n');
        await until('cat /tmp/f49','\nhello\n');
        assert.equal(initial-await free(),51);
        await until('mkfile /tmp/large 150','76800');
        await until('fsck','FSCK OK');
        const raw=Buffer.alloc(blocks*512);
        for(let i=0;i<blocks;i++) raw.set(await sp.disks[1].read(i),512*i);
        fs.writeFileSync('out/stress.po',raw);
        console.log('V7 STRESS PASS');
        return;
    }
    assert.ok(screen().includes(card?'found slot '+slot:'Uthernet II W5100'),screen());
    await until('probe',card?'UTHERNET II SLOT '+slot:'W5100 ABSENT');
    await until('disk','BOOT SLOT '+drive+' BLOCKS '+blocks+' SWAP '+(blocks-256)+'-'+(blocks-1));
    await until('ifconfig',card?'W5100 SLOT '+slot:'W5100 ABSENT');
    if(peripherals) {
        await until('cards','Super Serial Card (SSC)');
        serialKeys.push(...Buffer.from('echo SERIALOK\rconsole apple80\r'));
        await until('console serial','apple80 80x24');
        assert.ok(serialText.includes('\r\nSERIALOK\r\n'));
        await until('console local','apple80 80x24');
        return {until,screen};
    }
    if(quick) return;
    await until('UNAME','2.65BSD 0.11.6 APPLE2E 65C02');
    await until('mem',nb+' AUX BANKS / '+(64+64*nb)+' KIB');
    await until('ls -FC','bin/');
    await until('cat /etc/motd','Welcome to 2.65BSD');
    await until('wc motd','1 3 19');
    await until('save hello123','SAVED');
    await until('cat note','\nhello123\n');
    await until('write msg file data','SAVED');
    // Sommet de la liste des blocs libres du modèle avant save.
    const original=initial;
    const first=original.readUInt16LE(522+4*(original.readUInt16LE(518)-1));
    const note=await sp.disks[1].read(first);
    assert.equal(Buffer.from(note).subarray(0,9).toString(),'hello123\n');
    await until('wc msg','1 2 10');
    if(nb===1 && blocks>=148) {
        // 10 octets initiaux puis huit lignes de 65 octets.
        for(let i=0;i<8;i++) await until('append msg '+'z'.repeat(64),'SAVED');
        await until('wc msg','9 10 530');
        const lastData=await sp.disks[1].read(first+2);
        assert.equal(lastData[17],10);
    }
    await until('rm msg','REMOVED');
    await until('cat msg','NO FILE');
    await until('write longfilename1234 test','BAD NAME');
    await until('rm /usr/bin/hello','READ ONLY');
    if(nb===1) {
        await until('mkdir /tmp/sub; cd /tmp/sub; pwd','\n/tmp/sub\n');
        await until('vi doc\riAlpha\rBeta\x1b:wq','VI EXIT');
        await until('cat doc','Alpha\nBeta');
        await until('vi doc\rggddpuu:q!','VI EXIT');
        await until('ed doc\r1d\rw\rq','\n5\n');
        await until('cat doc','\nBeta\n');
        await until('x=good; if true; then echo $x; else echo bad; fi','\ngood\n');
        await until('for i in aa bb; do echo $i; done','aa\nbb');
        await until('echo echo success > script','');
        await until('sh script','\nsuccess\n');
        await until('cc','usage: cc');
        await until("echo 'lda #65 jsr $0300' > demo.s",'#');
        await until('as demo.s demo','NATIVE BYTES');
        await until('run demo','\nA\n');
        await until('cd /; pwd' ,'\n/\n');
    }
    await until('echo one two | wc','1 2 8');
    await until('run hello'  ,'HELLO FROM DISK');
    await until('pipe','PIPE WORKS');
    await until('cache','HITS ');
    await until('/bin/let "(2+3)*4"','\n20\n');
    await until('echo $((7+3*8))','\n31\n');
    if(nb===1) {
        const last=await sp.disks[1].read(blocks-256+15);
        assert.ok(last.some(b=>b!==0),'bloc contexte de swap non écrit');
    }
    await until('run fork',tm?'PC!':timer?'P!C':'CP!');
    await until('ticks',timer?'IRQ ':'IRQ 0');
    if(timer) assert.ok(Number(screen().match(/IRQ (\d+)/)[1])>0);
    await until('run spawn','HELLO FROM DISK!');
    await until('run proctest','\nOK\n');
    await until("pipe produce consume","STREAM OK");
    await until('swap',nb>2?' DISK 0':' DISK ');
    return {until,screen};
}
(async()=>{
    if(process.argv.includes('--console')) {
        const terminal=await boot(Number(process.env.BANKS || 1));
        if(!terminal)return;
        const input=require('node:readline').createInterface({input:process.stdin});
        console.log(terminal.screen());
        for await(const line of input) {
            if(line==='.exit' || line.trim().toLowerCase()==='halt') break;
            if(!line || line.length>78 || /[^ -~]/.test(line)) continue;
            await terminal.until(line,'');
            console.log(terminal.screen());
        }
        return;
    }
    if(process.argv.includes('--crystal')){
        await boot(1,null,5,'crystal');
        await boot(16,new (require('./w5100.cjs').W5100)(),3,'both');return;
    }
    if(process.argv.includes('--slots')) {
        const {W5100}=require('./w5100.cjs');
        for(const slot of [1,2,3,4,5,6,7]) await boot(1,new W5100(),slot,true);
        console.log('SLOTS PASS');
        return;
    }
    if(process.argv.includes('--fault')) {
        await boot(1,null,3,'readonly');return boot(1,null,3,'discard');
    }
    if(process.argv.includes('--clock'))return boot(1,null,3,'clock');
    if(process.argv.includes('--bench')){
        await boot(1,null,3,'bench');return boot(16,null,3,'bench');
    }
    if(process.argv.includes('--limits'))return boot(1,null,3,'limits');
    if(process.argv.includes('--banks')){
        await boot(2,null,3,'banks');return boot(3,null,3,'banks');
    }
    if(process.argv.includes('--utils'))return boot(1,null,3,'utils');
    for(const mode of ['prodos','v11','pipes','filters'])if(process.argv.includes('--'+mode))return boot(Number(process.env.BANKS||1),null,3,mode);
    if(process.argv.includes('--toolchain'))return boot(Number(process.env.BANKS||1),null,3,'toolchain');
    if(process.argv.includes('--release'))return boot(Number(process.env.BANKS||1),null,3,'release');
    if(process.argv.includes('--large'))return boot(Number(process.env.BANKS||1),null,3,'large');
    if(process.argv.includes('--monitor'))return boot(Number(process.env.BANKS||1),null,3,'monitor');
    if(process.argv.includes('--bash205'))return boot(Number(process.env.BANKS||1),null,3,'bash205');
    if(process.argv.includes('--bash'))return boot(Number(process.env.BANKS||1),null,3,'bash');
    if(process.argv.includes('--find'))return boot(Number(process.env.BANKS||1),null,3,'find');
    if(process.argv.includes('--dev'))return boot(Number(process.env.BANKS||1),null,3,'dev');
    if(process.argv.includes('--unix'))return boot(1,null,3,'unix');
    if(process.argv.includes('--features'))return boot(1,null,3,'features');
    if(process.argv.includes('--stress'))return boot(1,null,3,'stress');
    if(process.argv.includes('--services')) return require('./services.cjs')(boot);
    const base=await boot(1);
    await boot(16);
    await boot(32);
    await base.until('tcp 192.0.2.1 7 test','W5100 ABSENT');
    await require('./w5100.cjs')(boot);
    console.log('PASS');
})().catch(e=>{console.error(e);process.exitCode=1;});
