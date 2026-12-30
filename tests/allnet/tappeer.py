"""One disposable FTP session on a private host-only TAP. No filesystem access."""
import socket

HOST = '192.168.65.1'
GUEST = '192.168.65.2'
FILES = {'alpha': b'NET-PASS\n', 'beta': b'SECOND-OK\n', 'part': b'NET-'}
FILES.update({'ft1': FILES['alpha'], 'ft2': FILES['beta'], 'ft*': b'ft1\r\nft2\r\n'})
EXPECTED = {'ft1': FILES['alpha'], 'ft2': FILES['beta'], 'back': FILES['beta']}


def accept(listener):
    sock, (address, _) = listener.accept()
    if address != GUEST:
        sock.close()
        raise ValueError('Unexpected peer')
    sock.settimeout(90)
    return sock


def session(control):
    def reply(line):
        control.sendall((line + '\r\n').encode('ascii'))

    reply('220 ready')
    reader = control.makefile('rb')
    offset = 0
    passive = active = None
    while True:
        line = reader.readline(256).decode('ascii').strip()
        if not line:
            raise EOFError('Disconnected before QUIT')
        cmd, _, arg = line.partition(' ')
        print('TCP', cmd, '' if cmd == 'PASS' else arg, flush=True)
        if cmd == 'QUIT':
            reply('221 bye')
            return
        if cmd == 'EPSV':
            passive = socket.create_server((HOST, 0))
            passive.settimeout(90)
            reply('229 (|||%d|)' % passive.getsockname()[1])
        elif cmd == 'PORT':
            target = bytes(map(int, arg.split(',')))
            if len(target) != 6 or target[:4] != socket.inet_aton(GUEST) or target[4] < 4:
                raise ValueError('Invalid data endpoint')
            active = (GUEST, int.from_bytes(target[4:], 'big'))
            reply('200 ok')
        elif cmd == 'REST':
            if arg != '4':
                raise ValueError('Wrong restart position')
            offset = 4
            reply('350 restart accepted')
        elif cmd in ('RETR', 'NLST', 'STOR'):
            reply('150 open')
            if active:
                data = socket.create_connection(active, 90, (HOST, 0))
                active = None
            else:
                with passive:
                    data = accept(passive)
                passive = None
            with data:
                if cmd in ('RETR', 'NLST'):
                    data.sendall(FILES[arg][offset:])
                    offset = 0
                else:
                    with data.makefile('rb') as upload:
                        body = upload.read(64)
                    if body != EXPECTED[arg]:
                        raise ValueError('Bad upload')
                    print('UPLOAD VERIFIED', len(body), flush=True)
            reply('226 OK')
        else:
            reply({'USER':'331 password', 'PASS':'230 ok', 'TYPE':'200 ok'}.get(cmd,'502 unsupported'))


if __name__ == '__main__':
    with socket.create_server((HOST, 2121)) as listener:
        listener.settimeout(180)
        print('READY', flush=True)
        with accept(listener) as client:
            session(client)
