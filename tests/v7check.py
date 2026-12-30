"""Check the nine V7 C routines through all three native PCC link paths.

Usage from the project root: python3 tests/v7check.py DEPS AUX_BANKS IMAGE
The guest builds each caller once and links its object three ways. All
compilations, executions and the final fsck share a private disk and boot.
"""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from ccmodes import Volume, check_executable


# Report the return pointer comparison and the whole destination, including
# both guards. Do not rely on any of the nine tested functions as an oracle.
COPY = br"""
#include <string.h>
show(b,r)
char *b,*r;
{
    int i;
    printf("%d",r==b+1);
    for(i=0;i<9;i++)printf(" %d",b[i]);
    puts("");
}
main()
{
    char b[9], *p;
    p=b+1;
    memset(b,35,9);
    show(b,strcpy(p,"abc"));
    show(b,strcat(p,"def"));
    show(b,strncat(p,"x",0));
    memset(b,35,9);
    show(b,strncpy(p,"abc",0));
    show(b,strncpy(p,"abcd",3));
    show(b,strncpy(p,"x",6));
    show(b,strncat(p,"bcde",2));
    show(b,strncat(p,"z",3));
    show(b,strcpy(p,""));
    return 0;
}
"""

# V7 strcmp and strncmp return the exact character difference. The target
# zero-extends char. V7 atoi skips space and tab but not newline.
READ = br"""
#include <string.h>
char text[262];
main()
{
    char a[3], b[3];
    a[0]=255;
    b[0]=128;
    a[1]=0;
    b[1]=0;
    memset(text,65,261);
    text[261]=0;
    printf("%d %d %d\n",strlen(""),strlen(a),strlen(text));
    printf("%d %d %d\n",strcmp(a,b),strcmp(b,a),strcmp("x","x"));
    printf("%d %d %d\n",strncmp(a,b,0),strncmp(a,b,1),strncmp("abc","abd",2));
    printf("%d %d %d\n",strncmp("abc","abd",3),strncmp("a","ab",2),strncmp("","",4));
    printf("%d %d %d\n",abs(-32767),abs(0),abs(777));
    printf("%d %d %d\n",atoi(" \t-1402x"),atoi("+125"),atoi("00034"));
    printf("%d %d %d\n",atoi("-"),atoi("\n81"),atoi("x17"));
    return 0;
}
"""

BUFFERS = (
    b"#abc\0####", b"#abcdef\0#", b"#abcdef\0#",
    b"#########", b"#abc#####", b"#x\0\0\0\0\0##",
    b"#xbc\0\0\0##", b"#xbcz\0\0##", b"#\0bcz\0\0##",
)
EXPECTED = {
    "copy": "\n".join("1 " + " ".join(map(str, buf)) for buf in BUFFERS),
    "read": "0 1 261\n127 -127 0\n0 127 0\n-1 -98 0\n32767 0 777\n-1402 125 34\n0 0 0",
}
MODELS = ("x80", "brk", "brk32")

PROBE = r"""
    async function check(cmd){
        await until(cmd,'');
        const lines=screen().split('\n'), pos=lines.lastIndexOf('# '+cmd);
        assert.ok(pos>=0,screen());
        const result=lines.slice(pos+1,-1).join('\n').trim();
        console.log(cmd,JSON.stringify(result));
        return result;
    }
    for (const [unit,expected] of Object.entries(EXPECTED)){
        const build=await check('cc -kr -O -c '+unit+'.c');
        assert.match(build,/OBJECT BYTES/);
        assert.doesNotMatch(build,/ERROR|FAIL|\b(?:cc|pcc|c2|as):/i);
        for (const model of MODELS){
            const name=unit+model;
            const link=await check('cc -m'+model+' -o '+name+' '+unit+'.o');
            assert.doesNotMatch(link,/ERROR|FAIL|\b(?:cc|ld|ld32):/i);
            assert.equal(await check(name),expected,name);
        }
    }
    assert.equal(await check('fsck'),'FSCK OK');
    fs.writeFileSync('ready.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
"""


def main():
    deps, banks, filename = sys.argv[1:]
    script = Path("tests/test-apple2js.cjs").read_text()
    boot = "else await until('','Cards: last scan');"
    assert script.count(boot) == 1
    probe = PROBE.replace("EXPECTED", json.dumps(EXPECTED)).replace("MODELS", json.dumps(MODELS))
    script = script.replace(boot, boot + probe)
    disk = Volume(bytearray(Path(filename).read_bytes()))
    disk.file(2, "copy.c", COPY, 0o100644)
    disk.file(2, "read.c", READ, 0o100644)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(Path(deps).resolve())
        (folder / "boot.cjs").write_text(script)
        (folder / "private.po").write_bytes(disk.data)
        env = dict(os.environ, BANKS=banks, TIMER="2", MB_SLOT="1", INIT_TEST="1",
                   IMAGE=str(folder / "private.po"))
        subprocess.run(["node", "boot.cjs", "--console"], cwd=folder, env=env,
                       check=True, timeout=1200)
        ready = Volume(bytearray((folder / "ready.po").read_bytes()))
    for unit in EXPECTED:
        for model in MODELS:
            check_executable(ready, unit + model, model)
    assert not {".pcc.o", ".pcc.s", ".c2.s"} & ready.entries(ready.entries(2)["tmp"]).keys()
    print("PASS V7 checks", (int(banks) + 1) * 64, "KiB")


if __name__ == "__main__":
    main()
