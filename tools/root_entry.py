"""Generate one development console entry without putting a password in argv."""
from getpass import getpass
import argparse
import hashlib
import secrets

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rounds',type=int,choices=range(8,65),default=16)
    rounds = parser.parse_args().rounds
    password = getpass('New console password: ')
    if not 1 <= len(password) <= 63 or any(not 32 <= ord(c) <= 126 for c in password):
        raise SystemExit('Use 1 to 63 printable ASCII characters')
    if password != getpass('Repeat password: '):
        raise SystemExit('Passwords differ')
    salt = secrets.token_hex(16)
    digest = hashlib.pbkdf2_hmac('sha256',password.encode(),salt.encode(),rounds).hex()
    print(f'root:$pbkdf2-sha256${rounds:02d}${salt}${digest}:0:0:Superuser:/root:/bin/sh')
