"""Install dynamic MP1 bank leasing in the checked hybrid kernel."""
from pathlib import Path
import subprocess


def install(raw):
    obj = Path("tmp5/guest-banks")
    subprocess.run(["cl65", "-t", "none", "-o", obj, "tools/guest-banks.s"], check=True)
    code = obj.read_bytes()
    assert len(code) == 48

    def replace(block, offset, expected, new):
        pos = block * 512 + offset
        old = bytes.fromhex(expected)
        if isinstance(new, str):
            new = bytes.fromhex(new)
        assert len(new) == len(old) and raw[pos:pos+len(old)] == old, (block, offset)
        raw[pos:pos+len(old)] = new

    # Keep the boot map intact: 41 general banks and 23 for /tmp.
    # MP1 borrows 13..40 only after all users of those banks have drained.
    lease, posix = 65228, 65229
    replace(posix, 0xbd, "adf6efc940d00ead27f3c923b007adedefc940f007",
            "adf6efc929d00ead27f3c90cb007adedefc929f007")
    replace(lease, 6, "a923", "a90c")       # first conflicting task
    replace(lease, 38, "c923", "c90c")
    replace(lease, 74, "08", "02")          # X pages 2..26 in banks 16..40
    replace(lease, 80, "24", "1b")

    # /ram has a separate hash directory. Examine slots 184..1079,
    # including the tail of group 0, before publishing a single selector.
    replace(lease, 0xb0, "a903", "a900")
    replace(lease, 0xb9, "c908", "c905")
    replace(lease, 0xc0, "a90120f85fadd86620f85fa00ab1800a9001e8a00e20ab5a"
            "20f85f20eebb20e5bbd004a99880018a", code[:40])
    replace(posix, 0x1eb, "c903", "c901")
    replace(posix, 0x1f6, "00"*8, code[40:])
    replace(lease, 0xf4, "c907", "c904")
    replace(lease, 0xfa, "a918", "a938")

    # Preserve the hash modulus and X swap offsets during the lease.
    # Inhibit new allocations in the borrowed range until the last exit.
    replace(1041, 268, "adf6efc940d022adedefc923d01b20f622c9988ae9039011203f23c907d00588b180c918",
            "adf6efc929d022adedefc90cd01b20f622c9b88ae9009011203f23c904d00588b180c938")
    replace(65158, 255, "adf6efc940d01aadedefc923d013a005b180c908900db180c924",
            "adf6efc929d01aadedefc90cd013a005b180c902900db180c91b")
    replace(posix, 157, "40d012a200adedefc923", "29d012a200adedefc90c")

    # 13 is the shadow, 14..19 are fork pairs, 20..39 hold code,
    # and 40 holds the process. The kernel supplies physical selectors.
    replace(posix, 292, "a02b", "a014")
    replace(posix, 316, "a9238dedef", "a90c8dedef")
    replace(posix, 350, "ad0f679288adf466", "adf8669288addd66")
    replace(65227, 420, "bdf3668d809fbdf466", "bddc668d809fbddd66")
    replace(65252, 87, "a222", "a20b")
    replace(65252, 99, "a9408dedef60", "a9298dedef60")
    for block, offset in ((65237, 349), (65240, 200)):
        replace(block, offset, "adf6efc940d0038dedef", "adf6efc929d0038dedef")


def fix_hack(program):
    """Relocate the three table_word temporaries in the supplied MP1 image.

    ALTZP is off during lookup. The language card then belongs to the
    kernel. Use spare bytes in the guest's direct-call page instead,
    leaving the window tag at $9cfb..fc and the stub at $9cff intact.
    """
    assert program[19:22] == b"MP1"
    start = len(program) - 65536 + 0x8250
    code = program[start:start + 122]
    for old, new, instructions in (
        (0xd9e6, 0x9cfa, (0x8d, 0xac)),
        (0xd9e7, 0x9cfd, (0x8d, 0xad)),
        (0xd9e8, 0x9cfe, (0x8d, 0xad)),
    ):
        for op in instructions:
            operand = bytes([op]) + old.to_bytes(2, "little")
            assert code.count(operand) == 1
            code = code.replace(operand, bytes([op]) + new.to_bytes(2, "little"))
    return program[:start] + code + program[start + len(code):]
