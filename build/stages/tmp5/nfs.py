#!/usr/bin/env python3
"""Read-only loopback NFSv3 fixture. Only the single test object is accessible."""
import select, socket, struct, sys
from pathlib import Path

def words(*numbers):
    return struct.pack('!%dI'%len(numbers),*numbers)

def serve(q):
    program,version,proc=struct.unpack_from('!III',q,12)
    header=q[:4]+words(1,0,0,0,0,0)
    if program==100005 and proc==1:
        return header+words(4,1,1,1)
    if program==100003 and proc==3 and b'f32' in q:
        return header+words(4,2,0,0)
    if program==100003 and proc==6:
        offset,count=struct.unpack('!QI',q[-12:])
        data=source[offset:offset+min(count,1024)]
        return header+words(0,len(data),int(offset+len(data)>=len(source)),len(data))+data+bytes(-len(data)%4)
    raise ValueError(q.hex())

source=Path('pub/f32').read_bytes()
sockets=[]
for opt in ['-n','-m']:
    s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
    s.bind(('127.0.0.1',int(sys.argv[sys.argv.index(opt)+1])))
    sockets.append(s)
while True:
    for s in select.select(sockets,[],[])[0]:
        request,peer=s.recvfrom(4096)
        s.sendto(serve(request),peer)
