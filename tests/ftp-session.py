"""Exercise the FTP session through the Apple II keyboard."""
import os, subprocess, sys, tempfile
from pathlib import Path

deps, image = sys.argv[1:]
user="root"
harness = Path('tests/test-apple2js.cjs').read_text()
mark = "    if(quick==='readonly'||quick==='discard'||process.env.PHASOR_MODE)await until"
assert mark in harness
probe = r"""
    const account=process.env.TEST_USER, ps=account==='root'?'# _':'$ _';
    async function prompt(line,end) {
        reads=0;
        if(line!==null) keys.push(...Buffer.from(line+'\r'));
        const start=cpu.getCycles();
        for(let i=0;i<80000;i++){
            for(let j=0;j<1000;j++){
                if(!active && [0xc000+256*drive,0x801,0x1000].includes(cpu.getPC()))active=true;
                step();
            }
            if(reads>3 && !keys.length && screen().endsWith(end))return cpu.getCycles()-start;
            await tick();
        }
        throw Error(screen());
    }
    await prompt(null,'login:');
    await prompt(account,'Password:');
    await prompt(account,ps);
    async function run(cmd,expect='',end='ftp>'){
        await prompt(cmd,end);
        if(expect)assert.ok((cmd?screen().split(cmd+'\n').at(-1):screen()).includes(expect),screen());
        console.log('PASS',(cmd==='abc'||cmd==='bad')?'(hidden)':cmd);
    }
    await run('dhcp','DHCP BOUND',ps);
    if(process.env.DEMO_TEST){
        await run('su demo','','Password:');
        await run('demo','','$ _');
        await run('ftp srv.test','','Name (anonymous):');
        await run('anonymous','230 OK');
        await run('lcd /root','Command failed');
        await run('lcd /home/demo');
        await run('get test local','226 Complete');
        await run('quit','','$ _');
        await run('wc -c /home/demo/local','4804','$ _');
        return null;
    }
    await run('ftp');
    await run('?','mget');
    await run('open srv.test','','Name (anonymous):');
    await run('joe','','Password:');
    await run('bad','530 Refused');
    assert.ok(!screen().includes('bad'),screen());
    await run('user joe','','Password:');
    await run('abc','230 OK');
    assert.ok(!screen().includes('abc'),screen());
    await run('pwd','257');
    await run('status','binary');
    await run('system','250 Done');
    await run('mkdir lab','250 Done');
    await run('cd pub','250 Done');
    await run('cdup','250 Done');
    await run('rmdir lab','250 Done');
    await run('quote NOOP','250 Done');
    await run('ls','one.txt');
    await run('lcd /home/demo');
    await run('lpwd','/home/demo');
    await run('get test local','226 Complete');
    await run('get test local','FILE EXISTS');
    await run('put local copy','226 Complete');
    assert.equal(upload,payload.toString());
    await run('lls','local');
    await run('rename copy next','250 Done');
    await run('delete next','250 Done');
    fallback=true;
    await run('ascii','200 ASCII');
    await run('get text','226 Complete');
    upload='';
    await run('put text','226 Complete');
    assert.equal(upload,'foo\r\nbar\r\n');
    await run('binary','200 Binary');
    await run('passive','Active');
    await run('reget test text','226 Complete');
    assert.ok(commands.includes('REST 8'));
    upload='';
    await run('put text resumed','226 Complete');
    assert.equal(upload,'foo\nbar\n'+payload.subarray(8).toString());
    await run('passive','Passive');
    await run('prompt','Off');
    await run('mget foo bar','226 Complete');
    await run('mput foo bar','226 Complete');
    await run('mget *.txt','226 Complete');
    await run('mput *.txt','226 Complete');
    assert.ok(commands.includes('NLST *.txt')&&commands.includes('STOR two.txt'));
    await run('mdelete one.txt two.txt','250 Done');
    assert.ok(commands.includes('DELE two.txt'));
    await run('close','221 Goodbye');
    await run('open 10.0.0.7','','Name (anonymous):');
    await run('','230 OK');
    await run('bye','',ps);
    assert.ok(commands.includes('PASV')&&commands.includes('RNTO next')&&commands.includes('STOR bar'));
    await run('wc -c /home/demo/text','4804',ps);
    await run('ftp srv.test','','Name (anonymous):');
    await run('anonymous','230 OK');
    await run('quit','',ps);
    await run('fsck','FSCK OK',ps);
    return null;
"""
harness=harness.replace('    const io={',Path('tests/net-w5100.cjs').read_text()+'\n    const io={')
harness=harness.replace('ioSwitch(o,v) {','ioSwitch(o,v) { if(o>=164&&o<=167)return w5100(o,v);')
with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    (folder/'deps').symlink_to(Path(deps).resolve())
    (folder/'boot.cjs').write_text(harness.replace(mark,probe+mark))
    env=dict(os.environ,BANKS='1',TIMER='0',MB_SLOT='0',INIT_TEST='1',
             TEST_USER=user,IMAGE=str(Path(image).resolve()),NO_AUTOLOGIN='1')
    subprocess.run(['node','boot.cjs','--console'],cwd=folder,env=env,check=True)
