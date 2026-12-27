"""Recheck the two full compare/run.py binaries in alternating order."""
import argparse
import csv
import io
import statistics
import subprocess
import tempfile
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("before", type=Path)
parser.add_argument("after", type=Path)
parser.add_argument("out", type=Path)
args = parser.parse_args()
for file in ["inputs.txt", "skey.json", "xkey.json"]:
    if (args.before / file).read_bytes() != (args.after / file).read_bytes():
        raise ValueError(f"{file} differs")
rows = []
for pair in range(6):
    labels = ["before", "after"]
    if pair % 2:
        labels.reverse()
    for label in labels:
        directory = getattr(args, label).resolve()
        with tempfile.TemporaryDirectory() as tmp:
            raw = subprocess.check_output([directory / "runner", directory / "inputs.txt",
                                           "accuracy", "perf"], cwd=tmp, text=True)
        for row in csv.DictReader(io.StringIO(raw)):
            rows.append(dict(pair=pair + 1, build=label, **row))
for name in sorted({r["name"] for r in rows}):
    subset = [r for r in rows if r["name"] == name]
    if len(subset) != 60 or len({(r["nkeys"], r["checksum"]) for r in subset}) != 1:
        raise ValueError(f"Inconsistent run {name}")
    for build in ["before", "after"]:
        values = [float(r["ns_per_key"]) for r in subset if r["build"] == build]
        print(name, build, statistics.median(values))
args.out.mkdir(parents=True, exist_ok=True)
with (args.out / "full-runner.csv").open("w", newline="") as f:
    writer = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
