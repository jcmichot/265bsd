"""Reprendre les tables LALR de GNU Bash 1.14.7 sans bison sur l'hôte."""
from pathlib import Path
import hashlib, re, tarfile
archive = Path('contrib/bash-1.14.7.tar.gz')
if hashlib.sha256(archive.read_bytes()).hexdigest() != '7a6157554bda77e3cf5386f56457c5fad1ee370e2199bc35153bf0d04d029d27':
    raise ValueError('Version de la grammaire inattendue')
with tarfile.open(archive) as tar:
    source = tar.extractfile('bash-1.14.7/y.tab.c').read().decode('latin1')
with Path('out/grammar.h').open('w') as out:
    print('/* GNU Bash 1.14.7, parse.y, Bison 1.25. Voir contrib/bash-1.14.7/COPYING. */',file=out)
    for name in ['yyr1','yyr2','yydefact','yydefgoto','yypact','yypgoto','yytable','yycheck']:
        data = source.split(name+'[] = {')[1].split('}')[0]
        nums = list(map(int,re.findall(r'-?\d+',data)))
        kind = 'u8' if min(nums)>=0 and max(nums)<256 else 'int'
        print('static const',kind,name+'[] = {',data.replace('-32768','(-32767-1)'),' };',file=out)
    assert len(nums)==534

# Le mkbuiltins de la distribution VAX a déjà produit la table d'aide.
# Conserver uniquement les syntaxes utilisables telles quelles sur BSD65.
import json
vax = Path('contrib/vax')
for name in ['builtins/builtins.c','version.h']:
    data=(vax/name).read_bytes()
    signature=hashlib.sha256(data).hexdigest()+' bash-1.14.7/'+name
    if signature not in (vax/'compare.txt').read_text().splitlines():
        raise ValueError('Fichier VAX modifié '+name)
text=(vax/'builtins/builtins.c').read_text(encoding='latin1')
entries=dict(re.findall(r'^  \{ "([^"]+)",[^\n]*\n\s+"([^"]+)" \}',text,re.M))
with Path('out/bashhelp.h').open('w') as out:
    print('/* GNU Bash builtins.c, mkbuiltins, BSD VAX. */',file=out)
    print('static const char *usage[]={',file=out)
    for name in 'cd pwd echo exit return test for case if while until'.split():
        print(json.dumps(entries[name]),',',file=out)
    print('0};',file=out)
version=(vax/'version.h').read_text(encoding='latin1')
dist=re.search(r'#define DISTVERSION "([0-9.]+)"',version)[1]
patch=re.search(r'#define PATCHLEVEL (\d+)',version)[1]
with Path('out/bashhelp.h').open('a') as out:
    print('#define SHELL_VERSION',json.dumps(dist+'.'+patch),file=out)
