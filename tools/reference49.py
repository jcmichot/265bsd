"""Stamp the validated disk without changing allocation or offsets."""
from hashlib import sha256
from pathlib import Path

disk = Path("netcd.po").read_bytes()
if sha256(disk).hexdigest() != "ddafcee133415438325397e00fe8f2dca38d73c41b0d0ddc5761f57682beb06f":
    raise SystemExit("Incorrect network checkpoint")
if disk.count(b"0.27.48") != 253:
    raise SystemExit("Unexpected version count")
Path("rebuilt.po").write_bytes(disk.replace(b"0.27.48", b"0.27.49"))
