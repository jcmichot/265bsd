"""Verify console transcripts for the four configurations and the SMB fixture."""
from pathlib import Path
import sys

def verify(directory, expected):
    trace = (Path(directory) / "trace").read_text()
    for phrase in [*expected, "COMPLETE"]:
        if phrase not in trace:
            raise SystemExit(f"{directory}: missing {phrase}")
    print(directory, "PASS")

if __name__ == "__main__":
    for directory in sys.argv[1:5]:
        verify(directory, [
            "[1] Stopped cksum|[2] Stopped dd",
            "[1] Running cksum|[2] Running dd",
            "# fg 2|46+1 records in|46+1 records out",
            "# fg 1|244982172 14218 /bin/dd",
            "286169558 23685 /tmp/sample",
            "[1] Stopped grep|# fg|# _",
        ])
    verify(sys.argv[5], ["[4] Stopped cksum", "244982172 14218 /bin/dd",
        "525937676 9949 /bin/grep", "2512027389 6266 /bin/cksum",
        "1166197933 10725 /bin/ls", "No scheduled tasks"])
    verify(sys.argv[6], ["[1] Stopped cksum", "3950005125 123542 /smb/FLASHTEL.PNG"])
    verify(sys.argv[7], ["SMB 08 C0000022 00002000"])
