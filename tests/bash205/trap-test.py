"""Check canonical input, a signal trap and return to interactive mode."""
from pathlib import Path
src=Path('tests/gnu-bench.py').read_text()
a=src.index('    for(const [cmd')
b=src.index("    await until('fsck'",a)
src=src[:a]+r"""
    keys.push(...Buffer.from('/bin/bash-2.05b -i\recho BEFORE\rtrap "echo TRAPPED" USR1\rkill -USR1 $$\recho AFTER\rtrap - USR1\rexit\recho END\r'));
    await until('','END');
    console.log(screen());
    for(const s of ['BEFORE','TRAPPED','AFTER'])
        assert.ok(screen().includes('\n'+s+'\n'),s);
"""+src[b:]
src=src.replace('mark="await', '''src=src.replace('keys.shift(); reads=0;', 'if(keys[0]===13)console.log(screen().split(String.fromCharCode(10)).slice(-3));keys.shift(); reads=0;')
mark="await''')
exec(src)
