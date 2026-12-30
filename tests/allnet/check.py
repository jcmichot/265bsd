"""Check individual command output, excluding lines left from earlier tests."""
from pathlib import Path
import re
import sys

def read(path):
    jobs, screens, replies = {}, {}, {}
    data = Path(path).read_bytes().decode('ascii', errors='replace')
    for line in data.splitlines():
        fields = line.split('\t', 3)
        if len(fields) != 4 or fields[0] not in ('JOB', 'END', 'REPLY'):
            continue
        kind, number, elapsed, body = fields
        n = int(number)
        if kind == 'JOB':
            jobs[n] = body
        elif kind == 'END' and n:
            # Only inspect the terminal output since the command was echoed.
            screens[n] = body.rsplit(jobs[n] + '|', 1)[-1].rsplit('|', 1)[0]
        elif kind == 'REPLY':
            match = re.search(r'icmp_seq=(\d+) ', body)
            if match:
                replies.setdefault(n, {})[int(match[1])] = float(elapsed)
    return jobs, screens, replies, data

def check(path):
    jobs, screens, times, data = read(path)
    first = jobs.get(1, '')
    if first.startswith('ping -f '):
        for n in range(1,14):
            count = 5 if n <= 10 else 50
            output = screens.get(n, '')
            expected = f'{count} packets transmitted, {count} packets received, 0.0%'
            yield n, jobs.get(n, ''), expected in output and 'COMPLETE' in data, output
        return
    if first == 'ifconfig 192.168.65.2/24':
        # The host-only TAP suite starts with explicit guest addressing.
        jobs = {k-1:v for k,v in jobs.items() if k>1}
        screens = {k-1:v for k,v in screens.items() if k>1}
        first = jobs.get(1, '')
        if not first.startswith('ftpcli '):
            raise ValueError('Missing TAP FTP session')
    if first.startswith('ftpcli '):
        expected = ['221 bye','NET-PASS','SECOND-OK','NET-PASS','SECOND-OK',
                    '5 packets received','5 packets received','50 packets received']
        wire = '\n'.join(line for line in data.splitlines()
                         if line.startswith(('TCP ', 'WSEND')))
        steps = ['RETR alpha','RETR beta','STOR alpha','STOR beta',
                 'RETR part','REST 4','RETR alpha','PORT ','RETR beta',
                 'PORT ','STOR back','QUIT']
        if 'NLST ft*' in wire:
            steps[:4] = ['NLST ft[*]', 'RETR ft1','RETR ft2','STOR ft1','STOR ft2']
        verified = re.findall(r'UPLOAD VERIFIED\s+(\d+)',data)
        for n, token in enumerate(expected, 1):
            output = screens.get(n, '')
            ok = token in output
            if n==1:
                ok &= bool(re.search('.*'.join(steps),wire,re.S))
                ok &= verified == ['9','10','10'] and '350 restart accepted' in output
            elif n<=5:
                ok &= output == token
            else:
                ok &= '0.0% packet loss' in output and 'COMPLETE' in data
            yield n, jobs.get(n, ''), ok, output
        return
    if first.startswith('listen '):
        expected = ['LISTEN', 'LISTEN', 'LISTEN', 'TELNET-OK', 'TCP-OK',
                    'UDP', 'SESSION OK', 'Proto ', '5 packets received']
    elif first.startswith('rsync '):
        expected = ['1025 bytes V7 MD4 OK', '1025', 'SESSION OK', '', 'SESSION OK', '1025']
    elif first == 'id':
        expected = ['uid=100', 'Root required', 'Root required', '2 packets received']
    else:
        expected = [
            ' netmask ', '5 packets received', '3 packets received', '5 packets received',
            'ping [-c', 'ping [-c', '2 packets received', '1 entries OK',
            'SESSION OK', 'NET-PASS', 'SESSION OK', '9 bytes V7 MD4 OK', 'NET-PASS',
            'NET-PASS', 'SESSION OK', 'NET-PASS', 'GUEST', 'note', 'NET-PASS',
            'OK', 'NET-PASS', 'NFS /net RO', 'note', 'NET-PASS', 'NFS GET OK',
            'NET-PASS', 'NFS OFF', 'SESSION OK', 'NET-PASS', '', '1 transferred, 0 skipped',
            'NET-PASS', '0 transferred, 1 skipped', 'Proto ', 'default via ', ' at ',
            '2  192.0.2.7'
        ]
    for n, token in enumerate(expected, 1):
        output = screens.get(n, '')
        valid = n in screens and token in output
        if first.startswith('listen '):
            if n == 1:
                valid &= 'hello' in data
            elif n == 2:
                valid &= '2.65BSD STATUS' in data and 'Bye' in data
            elif n == 3:
                valid &= all(x in data for x in ('220 2.65BSD','331 Guest','230 Guest','257 ','221 Bye'))
            elif n == 6:
                valid &= 'UDP-OK' in output or 'UDP sent|test' in output
        if first.startswith('rsync '):
            if n == 4:
                valid &= output in ('', '# _')
            elif n == 5:
                valid &= bool(re.search(r'UPLOAD VERIFIED\s+1025', data))
        if n == 11:
            valid &= bool(re.search(r'(TCP \d+ 5000 24 |WSEND\s+5000\s+).*NET-PASS', data))
        if n == 14:
            valid &= all(x in output for x in ('ftp> pwd','ftp> ls','ftp> binary','221 bye'))
        if n == 31:
            valid &= 'MD4 OK' in output
        yield n, jobs.get(n, ''), valid, output

if __name__ == '__main__':
    failed = False
    for name in sys.argv[1:]:
        for index, command, ok, output in check(name):
            if not ok:
                print(name, index, command, output[-100:])
                failed = True
    sys.exit(int(failed))
