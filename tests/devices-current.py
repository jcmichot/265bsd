"""Inject simple register fixtures into the existing Apple II test harness."""
from pathlib import Path
import tempfile,os,sys,subprocess
src=Path('tests/test-apple2js.cjs').read_text()
def patch(a,b):
    global src
    assert a in src,a
    src=src.replace(a,b,1)
patch("const peripherals=quick==='services';","const peripherals=true;")
patch("const io={",Path('tests/terminal-devices.cjs').read_text()+"\n    card=wiz;\n    const io={")
patch("read(p,o){","read(p,o){if(p===0xc3)return ({5:56,7:24,11:1,12:135})[o]||0;")
patch("write(p,o,v){","write(p,o,v){if(p===0xcc){textRAM[page*256+o]=v;writes++;return;}")
patch("ioSwitch(o,v) {","""ioSwitch(o,v) {
            if(o>=176&&o<=179){
                if(v!==undefined){
                    if(o===176)selected=v;
                    if(o===177)crt[selected]=v;
                    if(o===178)page=v&15;
                }
                return 0;
            }""")
patch("if(peripherals&&p===0xc5)","if(false)")
mark="await until('','Cards: last scan');"
patch(mark,mark+r"""
    await until('console serial 100 30\recho $COLUMNS $LINES $TERM\rconsole apple80','apple80 80x24');
    console.log(JSON.stringify(serialText.slice(-180)));
    assert.ok(serialText.includes('100 30 vt100'));
    await until('console ultraterm\recho $COLUMNS $LINES $TERM\rconsole apple80','apple80 80x24');
    console.log('CRTC',crt[1],crt[6],writes,textRAM.toString('ascii').trim().slice(0,200));
    assert.equal(crt[1],132);assert.equal(crt[6],24);
    assert.ok(textRAM.includes('132 24 ultraterm'));
    serialKeys.push(...Buffer.from('echo RXOK\rconsole apple80\r'));
    await until('console serial','apple80 80x24');
    assert.ok(serialText.includes('\r\nRXOK\r\n'));
    await until('console serial 132 32\rvi /tmp/wide\riwide\x1b:wq\rconsole apple80','apple80 80x24');
    assert.ok(serialText.includes('\x1b[32;1H'));
    await until('cat /tmp/wide','wide');
    serialText='';
    await until('console serial 132 32\rls -FC /bin\rconsole apple80','apple80 80x24');
    const longest=Math.max(...serialText.split('\r\n').map(s=>s.length));
    console.log('Longest ls row',longest);
    assert.ok(longest>80&&longest<=132);
    serialText='';
    await until('console serial 100 30\rtop 1\rqconsole apple80','apple80 80x24');
    assert.ok(serialText.includes('PID PPID')&&serialText.includes('\x1b[30;1H'));
    serialText='';
    await until('console serial 100 16\rls -l /bin | more\rqconsole apple80','apple80 80x24');
    assert.ok(serialText.includes('--More--'));
    const lines=serialText.split('--More--')[0].split('| more\r\n').pop().split('\r\n').length-1;
    console.log('Pager lines',lines);
    assert.equal(lines,14);
    await until('ifconfig 10.0.0.2 255.255.255.0 10.0.0.1','10.0.0.2');
    assert.equal(regs[15],10);
    const input=Buffer.concat([Buffer.from([255,251,31,255,250,31,0,120,0,32,255,240]),Buffer.from('echo $COLUMNS $LINES $TERM\rconsole apple80\r')]);
    input.copy(regs,0x7800);
    regs.writeUInt16BE(input.length,0x726);
    await until('console telnet 10.0.0.1 2323 90 28','apple80 80x24');
    console.log('Telnet',Buffer.from(wire).toString());
    assert.ok(Buffer.from(wire).includes('120 32 vt100'));
    assert.equal(regs[0x703],0);
    return null;
""")
with tempfile.TemporaryDirectory() as work:
    root=Path(work)
    (root/'deps').symlink_to(Path(sys.argv[1]).resolve())
    (root/'boot.cjs').write_text(src)
    env=dict(os.environ,BANKS=sys.argv[2],TIMER='2',MB_SLOT='1',SLOT='5',
             IMAGE=str(Path(os.getenv('IMAGE','265bsd-02716.po')).resolve()))
    subprocess.run(['node','boot.cjs','--console'],cwd=root,env=env,check=True,timeout=100)
