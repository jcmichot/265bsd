"""Configure an isolated copy for the synthetic network peer."""
from pathlib import Path
import sys
sys.path.insert(0,"../../tools")
from installbin import Volume
image = Path(sys.argv[1])
v = Volume(bytearray(image.read_bytes()))
i = v.entries(11)['rc.conf']
b = next(iter(v.blocks(i))) * 512
c = b'ifconfig_default="inet 192.168.65.2 netmask 255.255.255.0"\n'
v.data[b:b+len(c)] = c
v.put(v.node(i)+10,len(c))
image.write_bytes(v.data)
