"""Install X80 jobs on the verified disk and patch READLINE in place."""
flags = ('-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -C x80/x20.cfg '
         'x80/start.s SOURCE lazy/extended.c')
def wide(name, source, options):
    return av(image(cc(name, read(out/source), options, 0xbd00), 4, entry=0x7000))

# Keep the full conversion buffers in a separate overlay. The job variant
# can then checkpoint between chunks even when the logical bs is very large.
v.file(lib, 'ddconv', wide('ddconv', 'ddcmd.c', flags), 0o101555)
v.file(lib, 'xjob', bytes(512), 0o100600)
flags = '-D JOB_INODE=%d ' % v.entries(lib)['xjob'] + flags
install('dd', wide('dd', 'ddcmd.c', flags))
install('cksum', wide('cksum', 'checksum.inc', flags))

def assemble(name):
    run(f'cl65 -t none --cpu 65c02 -o lazy/{name} lazy/{name}.s')
    return (out/name).read_bytes()

def readline(addr, data):
    start = 65132*512 + addr-0x8600
    v.data[start:start+len(data)] = data

jobs = assemble('jobs')
names = assemble('names')
assert len(jobs)==154 and len(names)==164
readline(0x8c91,jobs[:50])
readline(0x97e1,jobs[50:132])
readline(0x87cf,jobs[132:])
readline(0x9448,bytes.fromhex('4c918c'))
readline(0x952a,bytes.fromhex('4cd887'))
readline(0x882c,names)
# COMMON must not overlap REC or the editor's prefix counters.
for addr in (0x86de,0x871a,0x873f,0x8c20,0x8c5a):
    readline(addr,b'\xa3')

state = 1026*512+0x503f-0x1000
assert v.data[state:state+2]==b'\xea\xea'
v.data[state:state+2] = bytes(2)
