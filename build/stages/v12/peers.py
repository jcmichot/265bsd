"""Private, temporary servers for the W5100 harness. All sockets are loopback."""
import json
import logging
import os
from pathlib import Path
import re
import socket
import sys
import threading

from impacket.smbserver import SimpleSMBServer
from pyftpdlib.authorizers import DummyAuthorizer
from pyftpdlib.handlers import FTPHandler
from pyftpdlib.servers import FTPServer

IP = "127.0.0.1"
ROOT = Path(os.environ["EXPORT"])


def daemon(start):
    threading.Thread(target=start, daemon=True).start()


def connect(port):
    return socket.create_connection((IP, port), timeout=5)


def receive(sock, size):
    data = sock.recv(size, socket.MSG_WAITALL)
    if len(data) != size:
        raise IOError("short TCP frame")
    return data


class Peers:
    def __init__(self):
        self.udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.udp.settimeout(4)
        self.ports = {2049: int(os.environ["NFS_PORT"]), 20048: int(os.environ["MOUNT_PORT"])}

        self.ports[892] = self.ports[20048]  # alternative guest port for mountd
        self.smb = SimpleSMBServer(listenAddress=IP, listenPort=0)
        self.smb.addShare("PUBLIC", str(ROOT), readOnly="yes")
        self.smb.setSMB2Support(True)
        daemon(self.smb.start)
        self.smbconn = None

        auth = DummyAuthorizer()
        auth.add_anonymous(str(ROOT), perm="elrw" if os.getenv("ALLOW_PUT") else "elr")
        FTPHandler.authorizer = auth
        self.ftp = FTPServer((IP, 0), FTPHandler)
        daemon(lambda: self.ftp.serve_forever(handle_exit=False))
        self.ftpconn = None
        self.line = None
        self.pending = b""
        self.data = None
        self.passive_port = None

    def request(self, action, port, packet):
        if action == "udp":
            dest = IP, self.ports[port]
            self.udp.sendto(packet, dest)
            reply, source = self.udp.recvfrom(65536)
            assert source == dest
            return reply, b""
        if action == "connect":
            if port == 80:
                self.http = b""
                return b"", b""
            if port == 445:
                if self.smbconn:
                    self.smbconn.close()
                self.smbconn = connect(self.smb.getServer().server_address[1])
                return b"", b""
            if port == 21:
                if self.ftpconn:
                    self.line.close()
                    self.ftpconn.close()
                self.ftpconn = connect(self.ftp.socket.getsockname()[1])
                self.line = self.ftpconn.makefile("rb")
                self.pending = b""
                self.passive_port = None
                return self.line.readline(), b""
            assert port == self.passive_port
            self.data = connect(port)
            return b"", b""
        if action == "finish":
            assert port == self.passive_port
            self.data.close()
            return self.line.readline(), b""
        assert action == "send"
        if port==self.passive_port:
            self.data.sendall(packet)
            return b"", b""
        if port == 80:
            self.http += packet
            if not self.http.endswith(b"\r\n\r\n"):
                return b"", b""
            name = self.http.split()[1][1:].decode()
            assert name in ("f16", "f32", "f256", "big")
            body = (ROOT / name).read_bytes()
            return b"HTTP/1.0 200 OK\r\nContent-Length: %d\r\n\r\n" % len(body) + body, b""
        if port == 445:
            assert int.from_bytes(packet[:4], "big") == len(packet)-4
            self.smbconn.sendall(packet)
            head = receive(self.smbconn, 4)
            return head+receive(self.smbconn, int.from_bytes(head, "big")), b""

        # Reassemble the real FTP client commands, including split USER/PASS.
        assert port == 21
        self.pending += packet
        if not self.pending.endswith(b"\r\n"):
            return b"", b""
        command = self.pending
        self.pending = b""
        self.ftpconn.sendall(command)
        reply = self.line.readline()
        payload = b""
        if command.startswith(b"EPSV"):
            self.passive_port = int(re.search(rb"\|\|\|(\d+)\|", reply)[1])
        if command.startswith(b"RETR"):
            assert reply.startswith(b"1"), reply
            with self.data, self.data.makefile("rb") as stream:
                payload = stream.read()
            reply += self.line.readline()
        return reply, payload


if __name__ == "__main__":
    logging.disable(logging.INFO)
    peers = Peers()
    for row in sys.stdin:
        operation, port, hexbytes = json.loads(row)
        result = peers.request(operation, port, bytes.fromhex(hexbytes))
        print(json.dumps([block.hex() for block in result]), flush=True)
    # Close the last TCP peer so Impacket's request thread can exit as well.
    if peers.smbconn:
        peers.smbconn.close()
    if peers.ftpconn:
        peers.line.close()
        peers.ftpconn.close()
    peers.udp.close()
