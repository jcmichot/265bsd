#!/usr/bin/env python3
"""Écho de test TCP et UDP, limité au pair Apple II du réseau TAP."""
import selectors
import socket

HOST = "192.168.65.1"
GUEST = "192.168.65.2"


def serve(host=HOST, guest=GUEST):
    with selectors.DefaultSelector() as selector, \
         socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp, \
         socket.socket(socket.AF_INET, socket.SOCK_STREAM) as tcp:
        tcp.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        udp.bind((host, 9000))
        tcp.bind((host, 9001))
        tcp.listen(1)
        selector.register(udp, selectors.EVENT_READ)
        selector.register(tcp, selectors.EVENT_READ)
        print(f"Écho local {host} UDP 9000, TCP 9001, pair {guest}", flush=True)
        while True:
            for key, _ in selector.select():
                try:
                    if key.fileobj is udp:
                        data, peer = udp.recvfrom(1024)
                        if peer[0] == guest:
                            udp.sendto(data, peer)
                    else:
                        conn, peer = tcp.accept()
                        with conn:
                            if peer[0] != guest:
                                continue
                            conn.settimeout(15)
                            data = conn.recv(1024)
                            if data:
                                conn.sendall(data)
                except OSError as error:
                    print(error, flush=True)


if __name__ == "__main__":
    try:
        serve()
    except KeyboardInterrupt:
        pass
