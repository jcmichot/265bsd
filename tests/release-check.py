"""Check the binaries and manuals in a freshly built V7 release image."""
import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from installbin import Volume


def inode(volume, path):
    number = 2
    for component in path.strip('/').split('/'):
        number = volume.entries(number)[component]
    return number


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('version', help='Expected kernel release, e.g. 0.27.39')
    parser.add_argument('--bash', type=Path, help='Reference GNU Bash executable')
    args = parser.parse_args()
    disk = Volume(bytearray(args.image.read_bytes()))
    release = args.version.encode('ascii')
    filename = "265bsd-" + args.version.replace(".", "") + ".po"  # Upstream release name in the embedded ASCII guide.

    # Include the EARLY boot overlay starting at block 1071.
    if args.image.name.endswith("-uid-wip1.po"):
        filename = args.image.name
    if b'2.65BSD ' + release + b' APPLE2E' not in disk.data[1026*512:1075*512]:
        raise SystemExit('Incorrect kernel banner')
    for path in ('bin/uname', 'bin/sysctl', 'bin/systat', 'bin/dmesg',
                 'usr/man/man1/bash-2.05b.1', 'usr/local/265BSD/UPDATE.TXT',
                 'usr/local/265BSD/README.TXT', 'usr/local/265BSD/EMULATORS.TXT',
                 'usr/local/265BSD/TECH.TXT'):
        data = disk.bytes(inode(disk, path))
        # Check the guide itself. Release numbers belong in the binaries.
        if path.endswith('.TXT'):
            folder = 'tests/release40/ascii' if release == b'0.27.40' else 'docs/ascii'
            if data != (ROOT / folder / Path(path).name).read_bytes():
                raise SystemExit('Incorrect guide in ' + path)
        elif release not in data:
            raise SystemExit('Incorrect release in ' + path)
        print('PASS', path)

    legacy = inode(disk, 'bin/bash')
    gnu = inode(disk, 'bin/bash-2.05b')
    if legacy != inode(disk, 'bin/bash-1.14.7') or legacy == gnu:
        raise SystemExit('Unexpected Bash aliases')
    if args.bash and disk.bytes(gnu) != args.bash.read_bytes():
        raise SystemExit('GNU Bash differs from the reference executable')
    print('PASS Bash aliases and executable checks')


if __name__ == '__main__':
    main()
