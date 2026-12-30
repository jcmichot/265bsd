"""Summarize end-to-end guest cycles from netlab/bench.py."""
from statistics import median
from pathlib import Path
import csv
folder=Path('tests/results/net-02734')
with (folder/'NET-02734.csv').open('w',newline='') as f:
    writer=csv.writer(f)
    writer.writerow(['image','operation','cycles_1','cycles_2','cycles_3','median_ms_1MHz','KiB_s_1MHz','kbit_s_1MHz'])
    for image in ('02733-net-wip2','02733-net-wip3','02734'):
        lines=(folder/(image+'.log')).read_text().splitlines()
        assert 'verified uploads 6' in lines
        for cmd in ('ftp srv.test get sample','ftp srv.test put sample','wget -O web http://srv.test/sample'):
            runs=[int(row.split()[-1]) for row in lines if row.startswith('RESULT '+cmd+' ')]
            assert len(runs)==3
            cycles=median(runs)
            writer.writerow([image,cmd,*runs,cycles/1000,round(8000000/cycles,3),round(65536000/cycles,3)])
