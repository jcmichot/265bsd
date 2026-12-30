"""Larger lex and yacc inputs, using the same timed command harness."""
from pathlib import Path
src=Path('tests/llvm11/utils.py').read_text()
a=src.index('for name,data in fixtures')
b=src.index('for cmd in commands:')
src=src[:a]+'''for name in ['big.l','big.y']:
    v.file(2,name,Path('tests/llvm11',name).read_bytes(),0o100644)
commands=['lex big.l','yacc big.y']
'''+src[b:]
src=src.replace("['dup','arch','touched']","['lex.yy.c','y.tab.c']").replace('if name not in result.entries(2):continue','assert name in result.entries(2)')
exec(compile(src,'grammar-bench.py','exec'))
