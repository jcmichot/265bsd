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
        await until('cat /test','\\ncoucou\\n');
        await until('dmesg','UTC V7 mounted');
        await until('uname -v','2.65BSD 0.27.16 APPLE2E');
        await until('sysctl kern.osrelease','kern.osrelease: 0.27.16');
        await until("df -h","MiB");
        await until("du -s /tmp"," /tmp");
        await until("less /test","coucou");
        await until("sync && echo FLUSHED","FLUSHED");
        assert.ok(!screen().includes("volume check failed"));
        seen.clear();
        await until("/bin/reboot","Cards: last scan");
        assert.ok(seen.has(0x801)&&seen.has(0x1000));
        await until("cat /test","coucou");
        await until('systat -vmstat -1','Context blocks');
        await until("/bin/bash --version","GNU bash 1.14.7");
        await until("bash -c 'for x in a{1,2}; do echo BASH-$x; done'","BASH-a2");
        await until("ls -FC /bin","cc*");
        await until("ls -la /tmp","drwxr-xr-x");
        await until("/bin/find / -name vi -print","/vi");
        await until("/bin/fsck","FSCK OK");
        await until('pipe produce /bin/wc','16 16 2048');
        await until('swap ','RAM ');
        await until('date','2024-');
        await until('uptime','load averages:');
        await until("systat -irq -1",process.env.NOIRQ?"Timer RTC polling":"Timer TimeMaster");
        await until('echo $((9+2*8))','25');
        await until('cat /vi','\\nPERSISTANCE\\n');
        await until('fsck','FSCK OK');
    } else {
        await until('diskcheck','WRITE READ RESTORE OK');
        if (!process.env.MIGRATE) await until("echo apple | tr a-z A-Z > /tmp/upper; cat /tmp/upper","\\nAPPLE\\n");
        await until('write /test coucou','SAVED');
        await until('cat /test','\\ncoucou\\n');
        await until('vi /vi\\riPERSISTANCE\\x1b:wq','VI EXIT');
        await until('run hello','HELLO FROM DISK');
    }
    child.stdin.end();return;
    if(process.argv.includes('--console')) {""",1)
s=s.replace('process.exitCode=1;','process.exit(1);')
Path('bridge.cjs').write_text(s)
PY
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
v=Volume(Path("work.po").read_bytes())
node=2
for name in ("var","log","messages"):
    node=v.entries(node)[name]
data=v.bytes(node).decode("ascii")
assert data.count("V7 mounted /dev/hd1")==3,data
assert data.count("UTC V7 mounted /dev/hd1")>=2,data
print("Journal persisted across three boots")
PY
