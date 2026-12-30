"""Exercise the installed V7 regex clients under Apple2js on a private disk copy."""
from pathlib import Path
import tempfile,subprocess,sys,os
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume
src=Path('tests/test-apple2js.cjs').read_text()
mark="await until('','Cards: last scan');"
assert mark in src
probe=r"""
    let failures=0;
    async function check(cmd,expected){
        console.log('RUN',cmd);
        await until(cmd,'');
        const result=screen().split(cmd+'\n').at(-1).split('\n').slice(0,-1).join('\n');
        console.log('OUT',result);
        if(result!==expected){console.log('FAIL',JSON.stringify(expected));failures++;}
    }
    await until("grep -n red\rblue\rred\r\x04","2:red");
    await check("grep -n '^red' rows","1:red 11\n3:red 33");
    await check("grep -i 'BLUE [0-9]*$' rows","blue 22");
    await check("grep '\\([0-9]\\)\\1$' rows","red 11\nblue 22\nred 33");
    await check("egrep '^(red|blue) [13]+$' rows","red 11\nred 33");
    await check("egrep -c 'bl?ue|33' rows","2");
    await check("egrep -v '^(blue|red)' rows","");
    await check("cat rows | grep red | wc -l","2");
    await check("grep -c '^0' big","5000");
    await check("grep -c 'a*$' edge","1");
    await check("grep a over","grep: line too long");
    await check("grep -n red last","1:red");
    await check("grep -c red rows last","rows:2\nlast:1");
    await check("egrep -f pats rows","blue 22\nred 33");
    await check("grep -x red rows","");
    await check("grep -c '[' rows || echo BAD","grep: syntax error\nBAD");
    await check("egrep '(' rows || echo BAD","egrep: syntax error\nBAD");
    await check("awk '/^(red|blue) [12]+$/ {print $1}' rows","red\nblue");
    await check("egrep -n '^(blue|red) [2-3]+$' rows","2:blue 22\n3:red 33");
    await check("egrep -x 'red|blue' rows","");
    await check("egrep -c '^[^b]' rows","2");
    await check("egrep '^(red|blue) (11|33)$' rows","red 11\nred 33");
    await check("grep -e blue -e 33 rows","blue 22\nred 33");
    await check("grep -f pats rows","blue 22\nred 33");
    await check("grep -c -f empty rows","0");
    await check("grep -c red < rows","2");
    await check("fgrep 'red 11' rows","red 11");
    await check("grep -v red rows","blue 22");
    await check("grep -l blue rows last","rows");
    await check("grep zzz rows || echo MISS","MISS");
    await check("grep red rows | egrep '33$'","red 33");
    await check("bash","");
    await check("/bin/grep 'red 11' rows","red 11");
    await check("exit","");
    await until("ed rows\r/^bl.*2$/\rs/^bl.*/changed/\rw\rq","");

    await check("cat rows","red 11\nchanged\nred 33");
    await until("vi rows\r/^ch[a-z]*$\rrC:wq","VI EXIT");
    await check("cat rows","red 11\nChanged\nred 33");
    await until("vi rows\r:%s/^r.d/ok/g\r:wq","VI EXIT");
    await check("cat rows","ok 11\nChanged\nok 33");
    await until('fsck','FSCK OK');
    if(failures)throw Error('failed checks '+failures);
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    fixtures={'empty':b'','pats':b'blue\n33\n','rows':b'red 11\nblue 22\nred 33\n','big':b'0123456789\n'*5000,
              'last':b'red','edge':b'a'*1024+b'\n','over':b'a'*1025+b'\n',
              }
    for name,data in fixtures.items():v.file(2,name,data,0o100644)
    (folder/'test.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=420,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(folder/'test.po'),INIT_TEST='1'))
