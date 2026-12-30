"""Summarize Apple2JS cycle counters at 1 MHz. Run from the project root."""
import csv
import json
from pathlib import Path
from statistics import median

folder = Path("tests/results/ref-02733")


def measurements(user):
    prefix = folder / (user + "-")
    names = json.loads(Path(str(prefix) + "names.json").read_text())
    changes = json.loads(Path(str(prefix) + "bench.json").read_text())
    assert len(names) == 16 and len(changes) == 12
    # Alternating open and stat. Discard the first pair for warm timings.
    cycles = {
        "lookup first": names[0]["lookups"][0],
        "lookup warm": median(x["lookups"][0] for x in names[2::2]),
        "open": median(x["cycles"] for x in names[2::2]),
        "stat": median(x["cycles"] for x in names[3::2]),
    }
    for i, op in enumerate(("create", "link", "unlink alias", "unlink last")):
        cycles[op] = median(x[2] for x in changes[i::4])
    for line in Path(str(prefix) + "console.log").read_text().splitlines():
        if line.startswith("SAMPLE "):
            command, samples = json.loads(line[7:])
            cycles[command] = median(samples[1:])
    assert len(cycles) == 11
    return cycles


base, root, demo = map(measurements, ("base", "root", "demo"))
with (folder / "UID-02733.csv").open("w", newline="") as output:
    writer = csv.writer(output)
    writer.writerow(["operation", "02732_ms", "root_ms", "demo_ms", "root_delta_pct", "demo_delta_pct"])
    for op, ref in base.items():
        writer.writerow([op, ref/1000, root[op]/1000, demo[op]/1000,
                         *[round(100*(row[op]/ref-1), 3) for row in (root, demo)]])
