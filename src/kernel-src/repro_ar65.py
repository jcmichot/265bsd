"""Canonicalize ar65 metadata for the copy installed on the V7 volume.

The host linker uses the original archive. Only timestamp fields in the
archive directory and the ca65 option and input-file tables may change.
"""
import os
from struct import unpack_from, pack_into


def canonical_archive(raw):
    data = bytearray(raw)
    epoch = int(os.environ.get("SOURCE_DATE_EPOCH", "1767225600"))
    if not 0 <= epoch < (1 << 32):
        raise ValueError("SOURCE_DATE_EPOCH must fit a 32-bit timestamp")

    def require(ok):
        if not ok:
            raise ValueError("Unsupported or malformed ar65/ca65 metadata")

    def number(pos, end):
        value = 0
        for shift in range(0, 35, 7):
            require(pos < end)
            byte = data[pos]
            pos += 1
            value |= (byte & 127) << shift
            if byte < 128:
                return value, pos
        raise ValueError("Invalid variable-length integer")

    def stamp(pos):
        pack_into("<I", data, pos, epoch)

    def normalize_object(base, size):
        magic, version = unpack_from("<IH", data, base)
        require(magic == 0x616e7a55 and version == 17 and size >= 96)
        # Directory entries in the object header are relative to its start.
        for header in (8, 16):
            offset, length = unpack_from("<II", data, base + header)
            require(96 <= offset and offset + length <= size)
            pos = base + offset
            end = pos + length
            count, pos = number(pos, end)
            for _ in range(count):
                key, pos = number(pos, end)
                if header == 8:
                    # Option 0x40 is the assembly time, encoded as a varint.
                    value, after = number(pos, end)
                    if key == 0x40:
                        # Keep all offsets unchanged even for small epochs.
                        require(after - pos == 5)
                        for i in range(5):
                            data[pos+i] = ((epoch >> (7*i)) & 127) | (128 if i < 4 else 0)
                    pos = after
                else:
                    # Source name index, fixed mtime, variable source size.
                    require(pos + 4 <= end)
                    stamp(pos)
                    _, pos = number(pos + 4, end)
            require(pos == end)

    magic, version, flags, directory = unpack_from("<IHHI", data)
    require(magic == 0x7a55616e and version == 13 and 12 <= directory < len(data))
    count, pos = number(directory, len(data))
    for _ in range(count):
        length, pos = number(pos, len(data))
        pos += length + 2  # member name and flags
        require(pos + 12 <= len(data))
        stamp(pos)
        base, size = unpack_from("<II", data, pos + 4)
        require(12 <= base and base + size <= directory)
        normalize_object(base, size)
        pos += 12
    require(pos == len(data))
    return bytes(data)
