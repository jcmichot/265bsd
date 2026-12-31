#!/bin/sh
# Usage : sh tests/test.sh /chemin/bsd65-0.27.16 avec deps déjà installées.
set -eu
src=$(cd "$1" && pwd)
base=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Un deuxième argument sélectionne les fichiers modèles de la 0.11.7.
initial=$base
if [ "$#" -gt 1 ]; then
    initial=$(cd "$2" && pwd)
    export MIGRATE=1
else
    unset MIGRATE
fi
cp -R tests "$initial/boot" "$initial/block.lua" "$tmp/"
cp "$initial/265bsd-02716.po" "$tmp/work.po"
ln -s "$src/deps" "$tmp/deps"
cd "$tmp"
python3 - "$src/test.cjs" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text().replace('    const video=',Path('tests/inject.cjs').read_text()+'\n    const video=')
s=s.replace("    if(process.argv.includes('--console')) {","""    if (process.env.REOPEN) {
        await until('cat /tmp/test','\\ncoucou\\n');
        await until('uname -v','2.65BSD 0.27.16 APPLE2E');
        await until('cd /dev','');
        await until('pwd','\\n/dev\\n');
        await until('ls -la','hd5');
        assert.ok(!screen().split('# ls -la').pop().includes('hd4'));
        await until('file ./console ../dev/null hd3','hd3: block special');
        await until('find . -type b -print','./hd5');
        await until('dd if=hd3 of=/tmp/raw bs=16 skip=64 count=1','records out');
        await until('hd /tmp/raw','DEMO');
        await until('rm /tmp/raw','');
        await until('cd ..','');
        await until('pwd','\\n/\\n');
        await until('dmesg','UTC hd5:');
        await until('cat /var/log/messages','UTC TimeMaster');
        await until('file /bin/ls' ,'BSD65 a.out 0407');
        await until('dd if=/bin/ls of=/tmp/header bs=16 count=1','1+0 records out');
        await until('hd /tmp/header','00000000 07 01');
        await until('od -x /tmp/header','0000000 0107');
        await until('dd if=/tmp/header of=/tmp/header','unsafe or invalid output');
        interruptHD=1;
        await until('hd /dev/hd2','^C');
        assert.equal(interruptHD,false);
        if(process.env.FLOPPY140)await until('hd /dev/hd2','00023000');
        await until('ls -la /','lost+found');
        assert.ok(screen().includes(' dev'));
        await until('file /dev/hd2' ,'block special');
        await until('dd if=/dev/hd2 of=/tmp/header bs=16 skip=64 count=1','records out');
        await until('hd /tmp/header','DEMO');
        await until('dd if=/dev/hd1 of=/tmp/header bs=16 count=1','records out');
        await until('rm /tmp/header','');
        await until('start sigwatch','READY');
        await until('ps','RUN');
        const id=Number(screen().match(/([0-9]+) 8 RUN .*sigwatch/)[1]);
        await until('kill -STOP '+id,'');
        await until('jobs','STOP');
        await until('kill -CONT '+id,'');
        await until('killall -USR1 sigwatch','SIGUSR1 OK');
        await until('start sigwatch','READY');
        await until('kill -9 '+id,'no such process');
        await until('kill -KILL '+(id+1),'');
        await until('dmesg','UTC signal 9');
        await until('run proctest' ,'OK');
        await until('ps','PID PPID');
        assert.ok(!screen().split('# ps').pop().includes('Shell:'));
        await until('uptime','load averages:');
        assert.ok(!screen().split('# uptime').pop().includes('Timer '));
        await until('sysctl kern.osrelease','kern.osrelease: 0.27.16');
        await until('df -hi','IUsed');
        await until('mkdir /pro','');
        await until('mount -t prodos /dev/hd2 /pro','ProDOS /pro RO');
        await until('ls -la /pro','HELLO');
        await until('df -h','/dev/hd2');
        await until('ls -l /dev','hd2');
        await until('cat /pro/hello','LUA-SECOND-DRIVE');

        await until('ls -l /bin | wc -l','119');
        await until('ls -l /bin | less\\r     ','write');
        await until('sysctl kern.maxproc','kern.maxproc: '+Math.min(64,Math.max(4,nb)));
        await until('benchmark -r','Benchmark complete');
        console.log(screen());
        assert.ok(screen().includes('clock MAME'));
        await until("df -h","MiB");
        await until("du -s /tmp"," /tmp");
        await until("less /tmp/test","coucou");
        await until("sync && echo FLUSHED","FLUSHED");
        assert.ok(!screen().includes("volume check failed"));
        await until('systat -vmstat -1','Context blocks');
        await until("/bin/bash --version","GNU bash 1.14.7");
        await until("bash -c 'for x in a{1,2}; do echo BASH-$x; done'","BASH-a2");
        await until("ls -FC /bin","cc*");
        await until("ls -la /tmp","drwxr-xr-x");
        await until("/bin/find /tmp -name vi -print","/tmp/vi");
        await until('qweqweqwe','qweqweqwe: not found');
        await until('find /tmp -name vi -ls','/tmp/vi');
        await until("echo 'int main(){return 0;}' > /tmp/ok.c","");
        await until("cc -o /tmp/p /tmp/ok.c && /tmp/p && echo NATIVEOK","\\nNATIVEOK\\n");
        await until("nm /tmp/p"," T main");
        await until("cat /pro/hello","LUA-SECOND-DRIVE");
        await until("umount /pro","unmounted");
        await until("/bin/fsck","FSCK OK");
        await until('pipe produce /bin/wc','16 16 2048');
        await until('swap ','RAM ');
        process.env.BADYEAR='5';
        await until('date','2024-');
        assert.ok(screen().split('\\n').at(-2).startsWith('2024-'));
        process.env.BADYEAR='4';
        await until('date','2024-');
        assert.ok(screen().split('\\n').at(-2).startsWith('2024-'));
        await until('sysctl kern.uptime','kern.uptime:');
        assert.ok(Number(screen().split('kern.uptime: ').pop().split('\\n')[0])<3600);
        await until('time /bin/ls /tmp','real ');
        await until('time ps','real ');
        assert.ok(!screen().includes('EXEC ERROR'));
        await until('uptime','load averages:');
        console.log(screen());
        await until('uptime','load averages:');
        await until("systat -irq -1",process.env.EVENTTIMER==="mouse"?"Timer AppleMouse II Hz "+process.env.MOUSE_HZ:process.env.MB_SLOT?"Timer Mockingboard":process.env.NOIRQ?"Timer RTC polling":"Timer TimeMaster");
        if(process.env.NOIRQ&&!process.env.MB_SLOT){
            // Le calendrier de la carte reste indépendant du temps simulé.
            process.env.JUMP_MS='1731060000';
            await until('uptime','20 days');
            console.log(screen());
        }
        await until('echo $((9+2*8))','25');
        await until('cat /tmp/vi','\\nPERSISTANCE\\n');
        await until('fsck','FSCK OK');
    } else {
        await until('diskcheck','WRITE READ RESTORE OK');
        if (!process.env.MIGRATE) await until("echo apple | tr a-z A-Z > /tmp/upper; cat /tmp/upper","\\nAPPLE\\n");
        await until('write /tmp/test coucou','SAVED');
        await until('cat /tmp/test','\\ncoucou\\n');
        await until('vi /tmp/vi\\riPERSISTANCE\\x1b:wq','VI EXIT');
        await until('run hello','HELLO FROM DISK');
    }
    child.stdin.end();return;
    if(process.argv.includes('--console')) {""",1)
s=s.replace('process.exitCode=1;','process.exit(1);')
Path('bridge.cjs').write_text(s)
PY
python3 tests/prodos.py
# Leave a gap to verify enumeration by device number.
cp prodos.po hd3.po
cp prodos.po hd5.po
export IMAGE=boot/START.PO
TIMER=2 node bridge.cjs --console
if [ -n "${MIGRATE:-}" ]; then
    python3 "$base/upgrade.py" work.po new.po --template "$base/265bsd-02716.po"
    mv new.po work.po
    rm -f boot/START.PO
    sh "$base/tools/makeboot.sh" work.po boot
    cp "$base/block.lua" .
fi
TIMER=2 REOPEN=1 node bridge.cjs --console
python3 "$base/tools/fsck.py" work.po
PYTHONPATH="$base/tools" python3 - <<'PY'
from pathlib import Path
from installbin import Volume
import re
v=Volume(Path("work.po").read_bytes())
root=v.entries(2)
assert v.entries(root["dev"])=={".":root["dev"],"..":2}
log=v.entries(v.entries(root["var"])["log"])["messages"]
lines=v.bytes(log).decode("ascii").splitlines()
assert any("UTC hd3:" in line for line in lines)
assert any("UTC signal 9" in line for line in lines)
assert all(re.match(r"^(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d UTC|\[clock unavailable\]) ",line) for line in lines)
print("On-disk dev and timestamped messages OK")
PY
