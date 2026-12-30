"""Comparer le port VAX à la distribution GNU sans exécuter les binaires."""
import hashlib
from pathlib import Path
import sys
import tarfile

def digest(data):
    return hashlib.sha256(data).hexdigest()

def members(path):
    with tarfile.open(path,'r:gz') as archive:
        return {f.name: digest(archive.extractfile(f).read())
                for f in archive if f.isfile()}

gnu=Path("contrib/bash-1.14.7.tar.gz")
vax=Path(sys.argv[1])
source=members(gnu)
build=members(vax)
common=source.keys() & build.keys()
different=[k for k in common if source[k]!=build[k]]
extra=sorted(build.keys()-source.keys())
print('GNU', digest(gnu.read_bytes()),len(source))
print('VAX', digest(vax.read_bytes()),len(build))
print('Identical',len(common)-len(different),'Different',len(different),
      'Missing',len(source.keys()-common),'Extra',len(extra))
for k in extra:
    print(build[k],k)
if different or source.keys()-common:
    raise SystemExit('Sources différentes')
