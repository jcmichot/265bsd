"""Check canonical input, a signal trap and return to interactive mode."""
from pathlib import Path
src=Path('tests/gnu-bench.py').read_text()
a=src.index('    for(const [cmd')
b=src.index("    await until('fsck'",a)
src=src[:a]+r"""
    keys.push(...Buffer.from('/bin/bash-2.05b -i\recho BEFORE\rread v\rABZ\x08C\recho "$v"\rtrap "echo TRAPPED" USR1\rkill -USR1 $$\recho AFTER\rtrap - USR1\rexit\recho END\r'));
    await until('','END');
    console.log(screen());
    for(const s of ['BEFORE','ABC','TRAPPED','AFTER'])
        assert.ok(screen().includes('\n'+s+'\n'),s);
"""+src[b:]
exec(src)
