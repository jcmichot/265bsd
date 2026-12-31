run('cl65 --cpu 65c02 -t none -o lazy/prefetch lazy/prefetch.s')
gate=(out/'prefetch').read_bytes()
def putgate(addr,data):
    off=1026*512+addr-0x1000
    v.data[off:off+len(data)]=data
assert len(gate)==58
putgate(0x1981,gate[:13])
putgate(0x67a2,gate[13:])
for branch in (0x6745,0x674c,0x6750,0x676c,0x6787):
    putgate(branch+1,bytes([0x67c4-branch-2]))
putgate(0x4191,bytes.fromhex('204350'))
putgate(0x5043,bytes.fromhex('a201'))
