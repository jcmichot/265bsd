"""Private FTP/HTTP peer plus single-client DHCP and DNS fixtures on high UDP ports."""
import functools
import http.server
import os
import socket
import socketserver
import sys
import threading
from pathlib import Path
from pyftpdlib.authorizers import DummyAuthorizer
from pyftpdlib.handlers import FTPHandler
from pyftpdlib.servers import FTPServer

host = os.environ.get('LAB_SERVER','127.0.0.1')
client = os.environ.get('LAB_CLIENT','127.0.0.1')
ip = socket.inet_aton(host)
root = Path(sys.argv[1]).resolve()
root.mkdir(exist_ok=True)
payload = bytes(range(256))*32
(root/'sample').write_bytes(payload)


class Probe(socketserver.BaseRequestHandler):
    def handle(self):
        data, sock = self.request
        if self.client_address[0]!=client:
            return
        if self.server.server_address[1]==10053:
            if data[12:] != b'\x03srv\x04test\0\0\1\0\1':
                return
            answer = data[:2]+b'\x81\x80\0\1\0\1\0\0\0\0'+data[12:]
            answer += bytes.fromhex('c00c000100010000003c0004')+ip
        else:
            if len(data)<250 or data[240:242]!=b'\x35\x01' or data[242] not in (1,3):
                return
            answer=bytearray(data[:240])
            answer[0]=2
            answer[16:20]=socket.inet_aton(client)
            answer.extend([53,1,2 if data[242]==1 else 5,54,4,*ip,
                           1,4,255,255,255,0,3,4,*ip,6,4,*ip,51,4,0,0,14,16,255])
        sock.sendto(answer,self.client_address)


class LabFTP(FTPHandler):
    passive_ports=range(42000,42016)

    def on_file_received(self, path):
        ok = Path(path).read_bytes() == payload
        print('VERIFIED' if ok else 'CORRUPT', Path(path).name, flush=True)

    def on_connect(self):
        if self.remote_ip!=client:
            self.close()


for server in (socketserver.UDPServer((host,10053),Probe),
               socketserver.UDPServer((host,10067),Probe),
               http.server.ThreadingHTTPServer((host,8080),functools.partial(
                   http.server.SimpleHTTPRequestHandler,directory=str(root)))):
    threading.Thread(target=server.serve_forever,daemon=True).start()
auth=DummyAuthorizer()
auth.add_anonymous(str(root),perm='elrw')
LabFTP.authorizer=auth
ftp=FTPServer((host,2121),LabFTP)
print('READY',flush=True)
ftp.serve_forever()
