"""Exercise the installed V7 sed under Apple2js on a private disk copy."""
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
    if(process.env.EXTRA){
        await until("sed 's/hello/HELLO/'\rhello world\r\x04","HELLO world");
        await check("sed -n 's/^red/ok/p' rows","ok 11\nok 33");
        await check("sed -n '1h;2g;2p' rows","red 11");
        await check("sed -n '1h;2H;3g;3p' rows","red 11\nblue 22");
        await check("sed -n '1h;3G;3P' rows","red 33");
        await check("sed -n 'n;p' rows","blue 22");
        await check("sed -n 'l' last","red");
        await check("sed -n '1s/red/a/;1p' rows","a 11");
        await check("sed -n ':loop;s/1//;t loop;1p' rows","red");
        await check("sed -n 's/a*/&&/p' edge","sed: Output line too long.");
        await check("sed -n '1h;1G' edge","sed: pattern space full");
        await check("sed 'b missing' rows","sed: Undefined label");
        await check("sed -n 's/blue/B/p' rows","B 22");
    }else{
        await check("sed -n '2p' rows","blue 22");
        await check("sed -n '1,2p' rows","red 11\nblue 22");
        await check("sed -n '/^red/p' rows","red 11\nred 33");
        await check("sed -n '/blue/,$p' rows","blue 22\nred 33");
        await check("sed -n '$=' rows","3");
        await check("sed -n '$p' rows rows","red 33");
        await check("sed -n 's/^\\([a-z]*\\) \\([0-9]*\\)$/\\2: \\1/p' rows","11: red\n22: blue\n33: red");
        await check("sed -n 's/[0-9][0-9]*/<&>/p' rows","red <11>\nblue <22>\nred <33>");
        await check("sed '1,2d' rows","red 33");
        await check("sed -n '1h;3G;3p' rows","red 33\nred 11");
        await check("sed -n '1h;2H;3x;3p' rows","red 11\nblue 22");
        await check("sed -n 'N;P;D' rows","red 11\nblue 22");
        await check("sed 'y/red/RED/' rows","RED 11\nbluE 22\nRED 33");
        await check("sed -e 's/red/a b/' -e '2d' rows","a b 11\na b 33");
        await check("sed -n '2!p' rows","red 11\nred 33");
        await check("sed -n '2{p;=;}' rows","blue 22\n2");
        await check("sed -n '2p;q' rows","");
        await check("sed -f edits rows","first\nRED 11\nextra\nchanged\nRED 33");
        await check("sed -n -f branch rows","R 11\nR 33");
        await check("sed -n '2w saved' rows","");
        await check("cat saved","blue 22");
        await check("sed '1r saved' rows","red 11\nblue 22\nblue 22\nred 33");
        await check("echo abab | sed s/a/Q/g","QbQb");
        await check("sed -n '2p' rows | cat","blue 22");
        await check("sed -n 's/red/RED/p' rows > redout","");
        await check("cat redout","RED 11\nRED 33");
        await check("sed -n '$=' big","5000");
        await check("sed -n '4999,$p' big","0123456789\n0123456789");
        await check("sed -n 's/a*/ok/p' edge","ok");
        await check("sed p over","sed: pattern space full");
        await check("sed 's/[a/b/' rows","sed: command garbled");
        await check("sed -n '/red/p' last","red");
        await check("sed -n 's/\\([0-9]\\)\\1/X/p' rows","red X\nblue X\nred X");
        await check("sed -n 's/red/R/;t hit;b;:hit;p' rows","R 11\nR 33");
        await check("sed -n '/red/{s//R/;p;};2p' rows","R 11\nblue 22\nR 33");
        await check("sed -n '1,2w pair' rows","");
        await check("cat pair","red 11\nblue 22");
        await check("sed -n '1N;s/\\n/:/p' rows","red 11:blue 22");
        await check("sed -n '3p' rows rows","red 33");
        await check("sed '2q' rows","red 11\nblue 22");
        await check("sed 's/ /_/g' rows","red_11\nblue_22\nred_33");
        await check("sed -g 's/1/a/' rows","red aa\nblue 22\nred 33");
        await check("sed -n 's/red/RED/w matches' rows","");
        await check("cat matches","RED 11\nRED 33");
        await check("sed -n '1p' edge | wc -c","1025");
        await check("cat edge | sed -n 's/a*/ok/p'","ok");
        await check("sed -n 's/z*/Q/gp' last","QrQeQd");
        await check("sed -n 's/[^0-9]*//p' rows","11\n22\n33");
        await check("sed -n '1p' < rows","red 11");
        await check("sed -n '1p' rows","red 11");
        await check("bash","");
        await check("/bin/sed -n 's/red/dark red/p' rows","dark red 11\ndark red 33");
        await check("exit","");
    }
    await until('fsck','FSCK OK');
    if(failures)throw Error('failed checks '+failures);
    return null;
"""
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(sys.argv[1]).resolve())
    v=Volume(bytearray(Path('265bsd-02716.po').read_bytes()))
    fixtures={'rows':b'red 11\nblue 22\nred 33\n','big':b'0123456789\n'*5000,
              'last':b'red','edge':b'a'*1024+b'\n','over':b'a'*1025+b'\n',
              'edits':b'1i\\\nfirst\n1a\\\nextra\n2c\\\nchanged\ns/red/RED/\n',
              'branch':b's/red/R/\nt hit\nb\n:hit\np\n'}
    for name,data in fixtures.items():v.file(2,name,data,0o100644)
    (folder/'test.po').write_bytes(v.data)
    (folder/'boot.cjs').write_text(src.replace(mark,mark+probe))
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,check=True,timeout=420,
        env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',
                 IMAGE=str(folder/'test.po'),INIT_TEST='1'))
