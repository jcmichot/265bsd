"""Echo UDP réservé au client csudp sur un segment de test isolé."""
import socket

with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as server:
    server.bind(("192.0.2.1", 6502))
    while True:
        # Un octet supplémentaire permet de rejeter les messages trop longs.
        data, peer = server.recvfrom(128)
        if peer == ("192.0.2.65", 49165) and 0 < len(data) <= 127:
            server.sendto(data, peer)
