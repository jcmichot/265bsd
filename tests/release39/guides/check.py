"""Boot the release on a private SmartPort volume and inspect live Apple text."""
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(root / "tools"))
from installbin import Volume


def file_bytes(disk, name):
    inode = 2
    for part in name.strip("/").split("/"):
        inode = disk.entries(inode)[part]
    return bytes(disk.bytes(inode))


def check_documents(contents):
    disk = Volume(contents)
    for filename in ["TECH.TXT", "EDITOR.TXT"]:
        actual = file_bytes(disk, "/usr/local/265BSD/" + filename)
        assert actual == (root / "docs" / "ascii" / filename).read_bytes(), filename
        print("PASS", filename, len(actual), sha256(actual).hexdigest(), flush=True)
    for topic in ["rsync", "mount", "nfs", "smb"]:
        page = topic + ".1"
        source = root / "rsync" if topic == "rsync" else root / "rootfs/usr/man/man1"
        assert file_bytes(disk, "/usr/man/man1/" + page) == (source / page).read_bytes(), page
    assert not {".vi-page", ".ue-page", ".na-page"} & disk.entries(2).keys()


def main():
    if len(sys.argv) != 3 or sys.argv[2] not in ("1", "31"):
        raise SystemExit("usage: python3 check.py /path/to/deps 1|31")
    source = (root / "tests/test-apple2js.cjs").read_text()
    start = "else await until('','Cards: last scan');"
    key = "keys.shift(); reads=0;"
    assert source.count(start) == source.count(key) == 1
    # Capture the text before the keyboard strobe clears a pending key.
    source = source.replace("const seen=new Set();",
                            "let pending=-1, snapshots=[]; const seen=new Set();")
    source = source.replace(key, """
        if(pending>=0 && keys.length && pending--===0)snapshots.push(screen());
        if(keys.length && keys[0]===32 && screen().includes('--More--'))
            snapshots.push(screen());
        keys.shift(); reads=0;
    """)
    source = source.replace(start, start + Path(__file__).with_name("probe.js").read_text())
    reference = root / "265bsd-02739.po"
    data = reference.read_bytes()
    digest = sha256(data).hexdigest()
    print("IMAGE", reference.name, digest, flush=True)
    check_documents(data)
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        (folder / "deps").symlink_to(Path(sys.argv[1]).resolve())
        (folder / "boot.cjs").write_text(source)
        (folder / "copy.po").write_bytes(data)
        env = dict(os.environ, BANKS=sys.argv[2], TIMER="2", MB_SLOT="1",
                   IMAGE="copy.po", INIT_TEST="1")
        subprocess.run(["node", "boot.cjs", "--console"], check=True, cwd=work, env=env)
        check_documents((folder / "after.po").read_bytes())
    assert sha256(reference.read_bytes()).hexdigest() == digest
    print("PASS original image unchanged, editors exited, no page file remains")


if __name__ == "__main__":
    main()
