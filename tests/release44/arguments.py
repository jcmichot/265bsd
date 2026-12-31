"""Create a disposable test disk or verify it after the MAME keyboard test."""
from pathlib import Path
import sys
sys.path.insert(0, 'tools')
from installbin import Volume


def read(disk, path):
    node = 2
    for part in path.split('/'):
        node = disk.entries(node)[part]
    return bytes(disk.bytes(node))


def checksum(data):
    value = 0
    for byte in data:
        value = ((value >> 1) + ((value & 1) << 15) + byte) & 65535
    return value


def prepare(source, target):
    disk = Volume(bytearray(source.read_bytes()))
    code = b'int add(int,int);\nint add(int x,int y){return x+y;}\n'
    code += b'int main(void){if(add(20,22)==42)puts("OK");return 0;}\n'
    disk.file(2, 't.c', code, 0o100644)
    directory = disk.directory(2, 'samples')
    for i in range(20):
        disk.file(directory, 'note%02d' % i, ('item%02d\n' % i).encode(), 0o100644)
    with target.open('xb') as out:
        out.write(disk.data)


def verify(target, log):
    disk = Volume(target.read_bytes())
    trace = log.read_text()
    names = ['/bin/' + n for n in disk.entries(disk.entries(2)['bin'])
             if n not in ('.', '..')]
    files = ['/samples/note%02d' % i for i in range(20)]
    sample = [('item%02d\n' % i).encode() for i in range(20)]
    assert read(disk, 'timed') == read(disk, 'niceout') == read(disk, 'list')
    assert read(disk, 'ls2') == read(disk, 'names')
    assert read(disk, 'counts2') == read(disk, 'counts')
    assert not {'aaa', 'bbb'}.intersection(disk.entries(2))
    remaining = set(disk.entries(disk.entries(2)['samples'])) - {'.', '..'}
    assert remaining == {'aa'} | {'note%d' % i for i in range(10, 20)}, remaining
    assert 'no space' not in trace and 'argument list too long' not in trace
    expected = (' '.join(names) + '\n').encode()
    assert read(disk, 'list') == expected
    assert sorted(read(disk, 'names').decode().splitlines()) == sorted(names)
    assert read(disk, 'multi') == (' '.join(files) + '\n').encode()
    assert read(disk, 'both') == b''.join(sample) + read(disk, 'etc/motd')
    assert read(disk, 'baseline') == read(disk, 'etc/motd')
    counts = ['1 1 7 ' + n for n in files] + ['20 20 140 total']
    assert read(disk, 'counts').decode().splitlines() == counts
    sums = [[str(checksum(s)), '1', n] for n, s in zip(files, sample)]
    assert [row.split() for row in read(disk, 'sums').decode().splitlines()] == sums
    assert './t|OK|' in trace and 'echo "/bin/*"|/bin/*|' in trace
    assert 'echo /bin/* | wc|1 %d %d|' % (len(names), len(expected)) in trace
    # Verify the extended input and repeated directory scans independently
    # of terminal wrapping. Copying into a directory preserves the basename.
    root = disk.entries(2)
    assert 'bb' not in root and root['aa'] == root['cc']
    for name in ('aa', 'cc', 'hh', 'dd'):
        assert read(disk, name) == sample[10], name
    suffix = (' '.join(files[10:]) + '\n').encode()
    assert read(disk, 'out') == expected + suffix
    assert read(disk, 'after') == suffix
    assert read(disk, 'ls3') == suffix.replace(b' ', b'\n')
    assert read(disk, 'last') == expected
    assert read(disk, 'diskuse').startswith(b'Filesystem')
    assert read(disk, 'invalid') == b''
    assert '/samples: cannot open for reading' in trace
    assert read(disk, 'samples/aa') == sample[10]
    assert 'echo /samples/note10/*|/samples/note10/*|' in trace
    assert 'echo /unknown/*|/unknown/*|' in trace
    assert 'COMPLETE' in trace
    print('PASS', target, len(names), 'names', len(expected), 'bytes')


if __name__ == '__main__':
    if len(sys.argv) != 4 or sys.argv[1] not in ('prepare', 'verify'):
        sys.exit('prepare IMAGE WORK.PO or verify WORK.PO TRACE')
    action = prepare if sys.argv[1] == 'prepare' else verify
    action(Path(sys.argv[2]), Path(sys.argv[3]))
