"""Private Ethernet cable between two preconfigured Linux TAP endpoints."""
import fcntl
import os
import select
import socket
import struct
import sys
import array

def attach(namespace, device):
    # A worker switches network namespace only to open an existing TAP.
    parent, child = socket.socketpair()
    pid=os.fork()
    if pid==0:
        parent.close()
        os.setns(os.open('/run/netns/'+namespace,os.O_RDONLY),0)
        fd=os.open('/dev/net/tun',os.O_RDWR)
        fcntl.ioctl(fd,0x400454ca,struct.pack('16sH',device.encode(),0x1002))
        socket.send_fds(child,[b'x'],[fd])
        os._exit(0)
    child.close()
    _,fds,_,_=socket.recv_fds(parent,1,1)
    if os.waitpid(pid,0)[1] or not fds:
        raise RuntimeError('TAP attachment failed')
    return fds[0]

a,b=attach(sys.argv[1],'tap65'),attach(sys.argv[2],'tap66')
print('TAP ready',flush=True)
while True:
    for source in select.select([a,b],[],[])[0]:
        frame=os.read(source,65536)
        if not frame:
            raise RuntimeError('TAP closed')
        os.write(b if source==a else a,frame)
