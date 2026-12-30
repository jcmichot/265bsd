"""Replay WIP14 negative fixtures on the 65C02 and verify driver recovery.

Usage: python3 tests/f77reject.py DEPS IMAGE
"""
import ast
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, "tools")
from installbin import Volume

def negatives():
    # Keep one authoritative copy of the test programs and expected phases.
    source = Path("ports/f77/tools/test-host.py")
    fields = {}
    for assignment in ast.walk(ast.parse(source.read_text())):
        if isinstance(assignment, ast.Assign):
            key = getattr(assignment.targets[0], "id", None)
            if key in ("bad", "rejected_by"):
                fields[key] = ast.literal_eval(assignment.value)
    for name, body in fields["bad"].items():
        text = "      PROGRAM BAD\n" + body + "      END\n"
        if name in ("common_type", "common_length"):
            text += "      SUBROUTINE S\n      REAL R\n      COMMON /X/ R\n      END\n"
        yield name, fields["rejected_by"][name], text

CHECK = r"""
    for (const [file, name, pass] of CASES) {
        const cmd='f77 '+file+' badout';
        await until(cmd,'');
        const msg=screen().split('# '+cmd+'\n').at(-1);
        assert.ok(msg.includes('f77'+pass+':')&&!msg.includes('F77 DRIVER OK'),screen());
        await until('echo $?','');
        assert.ok(/\n[1-9][0-9]*\n# _$/.test(screen()),screen());
        await until('f77 -clean','');
        await until('rmdir /tmp/f77job','');
        console.log('REJECT',name,pass);
    }
    await until('f77 args.f good','F77 DRIVER OK');
    await until('good','70001');
    await until('fsck','FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""

def run():
    deps,image=sys.argv[1:]
    disk=Volume(bytearray(Path(image).read_bytes()))
    cases=[]
    for i,(name,stage,text) in enumerate(negatives()):
        filename=f"bad{i}.f"
        disk.file(2,filename,text.encode(),0o100644)
        cases.append((filename,name,stage))
    assert len(cases)==19
    disk.file(2,'args.f',Path('ports/f77/tests/args.f').read_bytes(),0o100644)
    src=Path("tests/test-apple2js.cjs").read_text()
    boot="await until('','Cards: last scan');"
    assert boot in src
    src=src.replace(boot,boot+CHECK.replace("CASES",json.dumps(cases)),1)
    with tempfile.TemporaryDirectory() as work:
        folder=Path(work)
        (folder/"deps").symlink_to(Path(deps).resolve())
        (folder/"boot.cjs").write_text(src)
        (folder/"test.po").write_bytes(disk.data)
        env=dict(os.environ,BANKS="1",MB_SLOT="1",TIMER="2",INIT_TEST="1",IMAGE=str(folder/"test.po"))
        subprocess.run(["node","boot.cjs","--console"],cwd=work,env=env,check=True,timeout=1800)
        final=Volume((folder/"ready.po").read_bytes())
        assert 'badout' not in final.entries(2)
        assert 'f77job' not in final.entries(final.entries(2)['tmp'])

if __name__=="__main__":
    run()
