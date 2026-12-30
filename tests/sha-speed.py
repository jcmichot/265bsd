"""Measure public SHA-256 vectors on a private 65C02 disk, in guest cycles."""
from pathlib import Path
import tempfile, sys, os, subprocess, hashlib, struct, shutil, json
sys.path.insert(0,'tools')
from installbin import Volume

deps = Path(sys.argv[1]).resolve()
v = Volume(bytearray(Path(sys.argv[2]).read_bytes()))
core = Path(sys.argv[3] if len(sys.argv)>3 else 'x80/sha2block.s').resolve()
# Run in a private cc65 build directory. Extract the same round constants
# as login, and compare the resulting digests with the Python standard library.
login = Path('x80/login.c').read_text()
constants = login[login.index('#define WORDS'):login.index('static u8 inner')]
vectors = [b'0123456789abcdefroot',b'0123456789abcdef'*2+b'root',b'a'*55,b'a'*56,b'b'*95]
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(deps)
    shutil.copytree('x80',folder/'x80')
    shutil.copytree('kernel-src',folder/'kernel-src')
    shutil.copytree('bash',folder/'bash')
    for f in ('sys.h','monitor.h'):
        shutil.copy(folder/'kernel-src'/f,folder/f)
    shutil.copy(core,folder/'core.s')
    code='#include "lib.h"\n#include <string.h>\n'+constants
    code+='\nstatic const char *vectors[]={' + ','.join(json.dumps(s.decode()) for s in vectors)+'};\n'
    code+=r"""
static char hex_result[65];
void begin_sample(void){__asm__("nop");}
void end_sample(void){__asm__("nop");}
int program(int argc,char **argv)
{
    u8 i,j,n,left,c;
    const char *p;
    for(i=0;i<sizeof(vectors)/sizeof(vectors[0]);i++){
        p=vectors[i];
        begin_sample();
        left=n=strlen(p);
        memcpy(sha_state,initial,32);
        if(left>=64){
            memcpy(sha_block,p,64);
            sha_compress();
            p+=64;left-=64;
        }
        memset(sha_block,0,64);
        memcpy(sha_block,p,left);
        sha_block[left]=128;
        if(left>=56){sha_compress();memset(sha_block,0,64);}
        sha_block[62]=n>>5;
        sha_block[63]=n<<3;
        sha_compress();
        for(j=0;j<32;j++){
            c=sha_state[j^3];
            hex_result[2*j]="0123456789abcdef"[c>>4];
            hex_result[2*j+1]="0123456789abcdef"[c&15];
        }
        sha_clear();
        end_sample();
        puts80(hex_result);
    }
    return 0;
}
"""
    (folder/'probe.c').write_text(code)
    subprocess.run('cl65 -t none --cpu 65c02 -Os -I x80 -I kernel-src -C x80/x.cfg -Ln labels -o probe x80/start.s probe.c core.s x80/lib.c'.split(),cwd=folder,check=True)
    symbols={name:int(addr,16) for flag,addr,name in map(str.split,(folder/'labels').read_text().splitlines())}
    data=(folder/'probe').read_bytes()
    v.file(2,'shaprobe',struct.pack('<8H',0o407,len(data),0,0,0,0x8000,0,4)+data,0o101555)
    (folder/'private.po').write_bytes(v.data)
    src=Path('tests/test-apple2js.cjs').read_text()
    hook="""
    let shaSampling=false,shaStartCycle=0,shaSamples=[];
    function step(){
        if(shaSampling){
            const pc=cpu.getPC();
            if(pc===%d)shaStartCycle=cpu.getCycles();
            if(pc===%d && shaStartCycle){shaSamples.push(cpu.getCycles()-shaStartCycle);shaStartCycle=0;}
        }
    """%(symbols['._begin_sample'],symbols['._end_sample'])
    mark="else await until('','Cards: last scan');"
    verify="""
    shaSampling=true;
    await until('shaprobe','');
    console.log(screen());
    const expected=%s;
    assert.equal(shaSamples.length,expected.length);
    for(const digest of expected)assert.ok(screen().includes(digest));
    console.log('SHA256 PASS cycles',JSON.stringify(shaSamples));
    return null;
    """%json.dumps([hashlib.sha256(s).hexdigest() for s in vectors])
    (folder/'runner.cjs').write_text(src.replace('function step(){',hook).replace(mark,mark+verify))
    subprocess.run(['node','runner.cjs','--console'],cwd=folder,check=True,
        env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',IMAGE=str(folder/'private.po')))
