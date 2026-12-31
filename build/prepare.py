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
for source in ('README.md', 'rootfs', 'tools', 'docs', 'tests', 'contrib',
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

# Older stage tests check the loader in the isolated build directory.
import subprocess
(target / 'boot').mkdir()
subprocess.run(['sh', str(target / 'tools/makeboot.sh'),
                str(target / '265bsd-02750.po'), str(target / 'boot')], check=True)

# Earlier stages verify the historical disk byte for byte. Keep the current
# guides separate until the final image has passed those checks.
from zipfile import ZipFile
with ZipFile(root / 'build/legacy-guides.zip') as archive:
    for name in archive.namelist():
        current = target / 'current' / name
        current.parent.mkdir(parents=True, exist_ok=True)
        copy2(root / name, current)
        (target / name).write_bytes(archive.read(name))
