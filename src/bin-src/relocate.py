"""Relocations a.out. Comparer les liens à deux adresses alignées sur une page.
La table contient les offsets des octets hauts à incrémenter de un.
Seules les deux implantations contrôlées sont admises par le chargeur.
"""
from pathlib import Path
from struct import pack
import sys

binary = Path(sys.argv[1])
a = bytearray(binary.read_bytes())
b = Path(sys.argv[2]).read_bytes()
if len(a) != len(b):
    raise ValueError("Liens incompatibles")
table = bytearray()
for i, (x, y) in enumerate(zip(a,b)):
    if x == y:
        continue
    if y != x+1 or not 0x80 <= x < 0x9c:
        raise ValueError(f"Relogement non représentable à {i}")
    table += pack('<H',i)

binary.write_bytes(a+table+pack('<H',len(a)))
