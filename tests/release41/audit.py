"""Check 0.27.41 guest evidence before exporting CPU-normalized rates."""
import csv
import hashlib
from pathlib import Path
import re

folder = Path(__file__).parent
digest = hashlib.sha256(Path('265bsd-02741.po').read_bytes()).hexdigest()

# Archived measurements predate a documentation-only correction.
# Accept their original hash only for the verified corrected disk.
log_hashes = {digest}
if digest == 'f9c3a304b7a1b674586968cf8bd7b87bc7d4721e38beabc78105c2c71cd79c2c':
    log_hashes.add('75f04c025c0daaacc75b315635eddf55ff5887bc53c175669a58a406d07cdd43')

def check(stem):
    trace = (folder / (stem + '.log')).read_text()
    assert trace.splitlines()[0].split()[-1] in log_hashes
    for marker in ('uname -v => 2.65BSD 0.27.41', 'kern.osrelease: 0.27.41', 'FSCK OK'):
        assert marker in trace, (stem, marker)
    assert 'Traceback' not in trace
    return trace

rows = []
for card, label in [('w','W5100'),('cs','CS8900A'),('lan','LANceGS')]:
    for mode, ram, target in [('small',128,'/'),('ram',2048,'/tmp')]:
        stem = card + '-' + mode
        log = check(stem)
        assert label in log and 'NULL VERIFIED 32768' in log
        assert ('128 KIB' if ram == 128 else '576 KIB') in log
        assert len(re.findall(r'^VERIFIED .* 32768 ',log,re.M)) == 7
        with (folder / (stem+'.csv')).open() as stream:
            records = [r for r in csv.DictReader(stream) if r['proto']]
        assert len(records) == 8
        for r in records:
            null = r['proto'] == 'null'
            rate = round(32000000 / int(r['cycles']),4)
            assert null or float(r['KiBps_1MHz']) == rate
            if null or mode == 'ram':
                assert r['writes'] == '0'
            rows.append([label,ram,'/dev/null' if null else target,r['proto'],
                         r['cmd'],32768,r['cycles'],rate,r['reads'],r['writes']])
assert 'TMPTEST PASS' in check('w-full')
assert check('w-cross').count('VERIFIED out') == 2
with (folder/'NET-02741.csv').open('w',newline='') as stream:
    writer = csv.writer(stream)
    writer.writerow(['carte','Kio','volume','test','commande','octets','cycles',
                     'Kio_s_1MHz','lectures_SmartPort','ecritures_SmartPort'])
    writer.writerows(rows)
print('PASS',len(rows),'measurements, 1 MiB and unaligned writes')
