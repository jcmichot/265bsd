"""Resolve data references against distinct logical MP1 address ranges."""
import json
from pathlib import Path
import re

def layout(cfg, folder, banks, link):
    # The window and BRK exchange area remain native addresses. A data
    # access below $8000 or above $9fff needs translation before use.
    cfg=cfg.replace('MEMORY {','''MEMORY {
 ROM: file="rom.bin",start=$0200,size=$7e00;
 RW: file="rw.bin",start=$a000,size=$6000;''')
    for section,region in [('RODATA','ROM'),('DATA','RW'),('BSS','RW')]:
        cfg=cfg.replace(' '+section+': load=RAM',' '+section+': load='+region)
    (folder/'layout.cfg').write_text(cfg)
    if link('layout.cfg','layout',[]):
        raise SystemExit((folder/'layout.log').read_text()[-800:])
    report=(folder/'layout.map').read_text()
    segments={}
    for name in ['STARTUP','ONCE','CODE','RODATA','DATA','BSS']:
        line=re.search('^'+name+r'\s+(\w+)\s+(\w+)\s+(\w+)',report,re.M)
        segments[name]=[int(line[1],16),int(line[3],16)]
    if segments['STARTUP'][0]!=0x8000:raise ValueError('startup moved')
    if (folder/'layout').read_bytes()[3:6]!=b'MP1':raise ValueError('bad header')
    data=bytearray(65536)
    for name,path in [('RODATA','rom.bin'),('DATA','rw.bin')]:
        start,length=segments[name]
        raw=(folder/path).read_bytes()
        if len(raw)!=length:raise ValueError(path)
        data[start:start+length]=raw
    (folder/'data.bin').write_bytes(data)
    segments['banks']=banks
    (folder/'segments.json').write_text(json.dumps(segments,indent=2)+'\n')
    print(segments)
