"""Compare two complete F77 profiling runs. Keep raw counters in the report.

Arguments: baseline directory, candidate directory, output directory.
Each input must contain one f77profile.py JSON per case, RAM size and model.
Optionally pass two f77_native.py output directories to compare all 54 binaries.
"""
import csv
import hashlib
import json
from pathlib import Path
import sys

KEYS = ("cycles", "reads", "writes")
MODES = ("x80", "brk32", "overlay")


def index(path):
    runs = {}
    for filename in path.glob("*.json"):
        run = json.loads(filename.read_text())
        key = (run["case"], run["kib"], run["mode"])
        if key in runs:
            raise ValueError(f"duplicate measurement {key}")
        for i, counter in enumerate(KEYS, start=1):
            if run[counter] != sum(step[i] for step in run["profile"]):
                raise ValueError(f"trace mismatch for {counter} in {filename}")
        runs[key] = run
    return runs


def suite(directory):
    records = {}
    for session in "abcde":
        work = directory / session
        log = (work / "run.log").read_text()
        if "fsck => FSCK OK" not in log:
            raise ValueError(f"missing FSCK in {work}")
        for line in log.splitlines():
            if not line.startswith("PASS "):
                continue
            entry = json.loads(line[5:])
            name = entry["name"]
            if name in records:
                raise ValueError(f"duplicate {name}")
            entry["binary"] = (work / name).read_bytes()
            records[name] = entry
    if len(records) != 54:
        raise ValueError(f"expected 54 programs, found {len(records)}")
    return records


def counters(a, b):
    return [v[k] for k in KEYS for v in (a, b)] + [
        round(100 * (1 - b["cycles"] / a["cycles"]), 2)]


def compare():
    old, new, out, *native = map(Path, sys.argv[1:])
    out.mkdir(parents=True, exist_ok=True)
    names = [k + version for k in KEYS for version in ("17", "18")] + ["cycle_reduction_pct"]
    before, after = index(old), index(new)
    expected = [(case, kib, model) for case in ("args", "demo")
                for kib in (128, 512, 2048) for model in MODES]
    expected.append(("features", 128, "x80"))
    with (out / "matrix.csv").open("w", newline="") as file, (out / "passes.csv").open("w", newline="") as trace:
        matrix, passes = csv.writer(file), csv.writer(trace)
        matrix.writerow(["source", "KiB", "output", *names, "executable_sha256"])
        passes.writerow(["source", "KiB", "output", "version", "entry", *KEYS, "cycles_8000_bfff"])
        for key in expected:
            a, b = before[key], after[key]
            if a["sha256"] != b["sha256"]:
                raise ValueError(f"binary changed for {key}")
            matrix.writerow([*key, *counters(a, b), b["sha256"]])
            for version, run in (("0.27.17", a), ("0.27.18", b)):
                for row in run["profile"]:
                    passes.writerow([*key, version, *row])
    if not native:
        return
    first, second = map(suite, native)
    with (out / "native.csv").open("w", newline="") as file:
        table = csv.writer(file)
        table.writerow(["program", *names, "bytes", "executable_sha256", "stdout_lines"])
        for name, a in first.items():
            b = second[name]
            if a["binary"] != b["binary"] or a["output"] != b["output"]:
                raise ValueError(f"native result changed for {name}")
            table.writerow([name, *counters(a, b), len(b["binary"]),
                            hashlib.sha256(b["binary"]).hexdigest(), json.dumps(b["output"])])


if __name__ == "__main__":
    compare()
