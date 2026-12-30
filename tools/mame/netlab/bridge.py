"""Two W5100 client sockets backed by host TCP/UDP. Isolated test peer only."""
import os
import select
import socket
import struct
import sys
from pathlib import Path

PEER = os.environ.get('LAB_SERVER', '127.0.0.1')
SOURCE = os.environ.get('LAB_CLIENT', '127.0.0.1')
address = socket.inet_aton(PEER)


def word(buf, offset):
    return struct.unpack_from('!H', buf, offset)[0]


def put(buf, offset, value):
    struct.pack_into('!H', buf, offset, value & 65535)


class Channel:
    sock = None

    def close(self):
        if self.sock:
            self.sock.close()
            self.sock = None

    def handle(self, r, tx):
        cmd, dest, port = r[1], r[12:16], word(r, 16)
        r[1] = 0
        data = b''
        if cmd == 1:                       # OPEN
            self.close()
            r[32:48] = bytes(16)
            put(r, 32, 2048)
            r[3] = 34 if r[0] == 2 else 19
        elif cmd in (8,16):                # DISCON or CLOSE
            self.close()
            r[3] = 0
        elif cmd == 4:                     # CONNECT
            if dest != address or not (port in (21,80) or 42000 <= port <= 42015):
                raise OSError('outside lab')
            self.sock = socket.create_connection(
                (PEER, {21:2121,80:8080}.get(port,port)), 5, (SOURCE,0))
            r[3] = 23
        elif cmd == 32:                    # SEND
            start, end = word(r,34), word(r,36)
            length = (end-start)&65535
            if length > 2048:
                raise OSError('bad TX length')
            start &= 2047
            payload = (tx+tx)[start:start+length]
            if r[0] == 2:
                if not ((port == 67 and dest == b'\xff'*4) or (port == 53 and dest == address)):
                    raise OSError('outside UDP lab')
                self.close()
                self.sock = socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
                self.sock.bind((SOURCE,0))
                self.sock.connect((PEER,10000+port))
                self.sock.send(payload)
            else:
                self.sock.sendall(payload)
            put(r,34,end)
            r[2] |= 16
        elif cmd == 64:                    # RECV acknowledges guest reads
            put(r,38, (word(r,42)-word(r,40)) & 65535)
        elif cmd == 0 and self.sock and not word(r,38):
            if select.select([self.sock],[],[],0.005)[0]:
                data = self.sock.recv(2048)
                if r[0] == 2:
                    data = address + struct.pack('!HH',port,len(data)) + data
                elif not data:
                    r[3] = 28
                if len(data)>2048:
                    raise OSError('oversized UDP datagram')
                put(r,38,len(data))
                put(r,42,word(r,40)+len(data))
        return data


def serve(folder):
    channels = [Channel(),Channel()]
    with (folder/'request').open('rb') as src, (folder/'response').open('wb') as dst:
        while header := src.read(49):
            if len(header)!=49:
                break
            c = channels[header[0]]
            r = bytearray(header[1:])
            tx = src.read(2048) if r[1]==32 else b''
            try:
                data = c.handle(r,tx)
            except OSError as exc:
                print(exc,file=sys.stderr)
                c.close()
                r[2] |= 8
                r[3] = 0
                data = b''
            dst.write(r+struct.pack('!H',len(data))+data)
            dst.flush()


if __name__ == '__main__':
    serve(Path(sys.argv[1]))
