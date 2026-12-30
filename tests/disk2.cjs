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
    global.window=global;
    const DiskII=require('./deps/apple/js/cards/disk2.ts').default;
    const cardsFD={};
    for(const n of (process.env.FDS??'56')){
        const ctl=cardsFD[n]=new DiskII({cycles:()=>cpu.getCycles()},{driveLight(){},label(){},dirty(){}});
        for(const d of [1,2]){
            if(process.env.EMPTY===n+d)continue;
            const raw=Uint8Array.from(fs.readFileSync('prodos.po'));
            raw[1084]=23;raw[1085]=1; // HELLO au bloc 279, piste 34
            raw.set(Buffer.from('SLOT-'+n+'-DRIVE-'+d+'    '),279*512);
            await ctl.setBinary(d,'DEMO','po',raw.buffer);
        }
    }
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
    if(quick==='prodos'){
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
    const pia=new Uint8Array(4);

    const base=0x84+16*slot;
    const cs=quick==='crystal'||quick==='both'?new (require('./cs8900.cjs').Crystal)():null;
    let active=false, reads=0;
    const io={
        reset(){},
        read(p,o){
            if((tm||model==='tc')&&p===0xc0+cslot)return clockROM[o];
            if(peripherals&&p===0xc2)return ssc[o]||0;
            if(peripherals&&p===0xc5)return clockROM[o];
            if(cardsFD[p-192])return diskRom[o];
            return p===0xc0+drive?sp.read(p,o):0;},
        write(p,o,v){
            if(!timer || p!==0xc4) return;
            if(o===14) enabled=Boolean(v&128);
            if(o===4) latch=v;
            if(o===5) deadline=cpu.getCycles()+latch+256*v;
        },
        ioSwitch(o,v) {
            const fd=cardsFD[(o>>4)-8];
            if(fd)return fd.ioSwitch(o,v);
            // Modèle de la PIA. Une IRQ non acquittée reste active.
            const delta=o-(0x80+16*cslot);
            if(model==='tc'&&delta>=0&&delta<4){
                if(delta!==0)return 0;
                if(v!==undefined){
                    if(v===28)tcIndex=0;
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
                // Report an asserted PIA IRQ until the guest reads port A.
                if(o===0xc1 && enabled && cpu.getCycles()>=deadline)return 0x85;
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
            if(cardsFD[6] && active && v!==undefined && o>=0xe0 && o<=0xe7 && slot!==6 && drive!==6)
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
    function step(){
                cpu.step();
                if(enabled && cpu.getCycles()>=deadline) {
                    const old=cpu.getPC();
                    cpu.irq();
                    if(old!==cpu.getPC()) {
                        if(tm)irqCount++;
                        else deadline=Infinity;
                    }
                }
    }
    const seen=new Set();
    async function until(cmd,expected) {
        reads=0;
        if(cmd) keys.push(...Buffer.from(cmd+'\r'));
        for(let chunk=0;chunk<80000;chunk++){
            for(let i=0;i<2000;i++){
                const pc=cpu.getPC();
                if([0xc000+256*drive,0x801,0x1000].includes(pc)) seen.add(pc);
                if(pc===0x1000) active=true;
                step();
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
    await until('','Welcome to 2.65BSD');
    assert.equal(seen.size,3);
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
        const limit=Math.max(4,Math.min(32,nb));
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
        await until("echo 'int f(int x){return x*2;}' >> t.c","");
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
            const fields=screen().split('\n').at(-2).trim().split(/\s+/);
            assert.equal(fields[0],'V7');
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
        await until('time /bin/wc /motd','real ');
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
        await until('sigwatch &','[1]');
        await until('renice 5 1','Quantum 54 IRQ');
        await until('kill -USR1 1; wait','SIGUSR1 OK');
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
        await until('top -b','No scheduled tasks');
        await until('systat -vmstat\rpq','PID PPID');
        await until('vmstat 1 2','Delta read');
        await until('sigwatch &','[1]');
        await until('/bin/ps aux','1 0 RUN');
        await until('ps -s','H-USR1');
        await until('systat -vmstat 1 2','Delta read');
        await until('kill -USR1 1; wait','SIGUSR1 OK');
        await until('dmesg','signal 30');
        console.log('MONITOR PASS',nb);return;
    }
    if(quick==='bash'){
        await until('/bin/bash --version','GNU bash 1.14.7 - BSD65 partial port');
        await until('x=parent','');
        await until("bash -c 'x=child; cd /tmp; echo $x; pwd'","\nchild\n/tmp\n");
        await until('echo $x; pwd','\nparent\n/\n');
        await until("bash -c 'if false; then echo NO; elif true; then echo YES; fi'","\nYES\n");
        await until("bash -c 'case xyz in x*) echo CASE_OK ;; *) echo NO ;; esac'","\nCASE_OK\n");
        await until("bash -c '! false && echo BANG_OK'","\nBANG_OK\n");
        await until("bash -c 'i=0; while [ $i -lt 3 ]; do i=$(($i+1)); done; echo $i'","\n3\n");
        await until('bash','bash$ _');
        await until('echo $BASH_VERSION','\n1.14.7-bsd65\n');
        await until('help for','for NAME [in WORDS ... ;] do COMMANDS; done');
        await until("alias ll='ls -FC'",'');
        await until('ll /usr','include/\n');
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
        await until('bash /tmp/s Jean','\narg:pass\nouter:Jean\n');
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
        await until('cc -b -o /tmp/hello /tmp/t.c','');
        await until('/tmp/hello','\nHelloC\n');
        await until('cc -b -o /tmp/hello /tmp/t.c','output exists');
        await until('echo "int main( {" > /tmp/bad.c','');
        await until('cc /tmp/bad.c','bad parameter');
        await until('echo "#include <stdlib.h>" > /tmp/u.c','');
        await until("echo 'int main(){printf(\"abs=%d\",abs(-16));return 0;}' >> /tmp/u.c",'');
        await until('cc /tmp/u.c','');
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
        await measure('cat motd','Welcome to 2.65BSD');
        await measure('cat motd','Welcome to 2.65BSD');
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
        await until('uname','2.65BSD 0.11.6 APPLE2E');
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
        await until('echo $(cat motd)','\nWelcome to 2.65BSD\n');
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
        await until('spin &','[1]');
        await until('kill -17 1; jobs','1 0 STOP');
        await until('bg; ps','1 0 RUN');
        await until('kill -9 1; echo killed','\nkilled\n');
        await until('spin\r\x1a','STOPPED');
        await until("trap 'echo CAUGHT' INT",'');
        await until('fg\r\x03','\nCAUGHT\n');
        await until('echo $?','\n130\n');
        await until('sigwatch &','[1]');
        await until('ps','1 0 RUN');
        await until('kill -USR1 1; wait','SIGUSR1 OK');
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

        await until('cat /hd2/motd','Welcome to 2.65BSD');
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
        await until('','Welcome to 2.65BSD');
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
    assert.ok(screen().includes(card?'UTHERNET II SLOT '+slot:'W5100 ABSENT'),screen());
    await until('probe',card?'UTHERNET II SLOT '+slot:'W5100 ABSENT');
    await until('disk','BOOT SLOT '+drive+' BLOCKS '+blocks+' SWAP '+(blocks-256)+'-'+(blocks-1));
    await until('ifconfig',card?'W5100 SLOT '+slot:'W5100 ABSENT');
    if(peripherals) {
        await until('cards','SSC 2 THUNDERCLOCK 5');
        await until('console serial','SSC 9600 8N1');
        serialKeys.push(...Buffer.from('echo SERIALOK\r'));
        await until('','SERIALOK');
        assert.ok(serialText.includes('\r\nSERIALOK\r\n'));
        await until('console local','LOCAL');
        return {until,screen};
    }
    if(quick) return;
    await until('UNAME','2.65BSD 0.11.6 APPLE2E 65C02');
    await until('mem',nb+' AUX BANKS / '+(64+64*nb)+' KIB');
    await until('ls -FC','bin/');
    await until('cat motd','Welcome to 2.65BSD');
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
