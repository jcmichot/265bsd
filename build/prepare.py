"""Materialize the historical compiler paths without modifying the source tree."""
from pathlib import Path
from shutil import copytree, copy2
import sys

root = Path(__file__).resolve().parents[1]
target = Path(sys.argv[1]).resolve()
target.mkdir(parents=True, exist_ok=True)
if any(target.iterdir()) or root in target.parents:
    raise SystemExit("Use an empty directory outside the source tree")


def install(source, name=None):
    path = root / source
    dest = target / (name or path.name)
    if path.is_dir():
        copytree(path, dest)
    else:
        copy2(path, dest)


# Preserve the original include paths, linker scripts and verified stage inputs.
for folder in ('src', 'build/base', 'build/stages'):
    for path in (root / folder).iterdir():
        install(path)
for source in ('README.md', 'boot', 'rootfs', 'tools', 'docs', 'tests', 'contrib',
               'build/build-reference.sh', 'build/rebuild40.sh',
               'tools/logo', 'tools/mame/block.lua', 'tools/mame/netlab',
               'tools/mame/freebsd', 'tests/banc', 'tests/suites'):
    install(source)
for name in ('bash', 'pcc65', 'rsync'):
    install('contrib/' + name)
for name in ('nano', 'ue', 'ue3', 'vi2', 'viw'):
    install('contrib/editor/' + name)
install('contrib/editor', 'editors')
for name in ('ansi', 'f77', 'hack', 'pascal'):
    install('contrib/' + name, 'ports/' + name)
for image in root.glob('265bsd-*.po'):
    install(image)
