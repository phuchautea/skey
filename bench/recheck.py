"""Interleave two Release builds of the same bench/bench.c, retain every pair."""
import argparse
import csv
import hashlib
import json
import os
import platform
import statistics
import subprocess
from pathlib import Path

def read(exe):
    lines = subprocess.check_output([exe], text=True).splitlines()
    if len(lines) != 6:
        raise ValueError(lines)
    result = {}
    for line in lines[1:]:
        name, ns, unit, low, high, check = line.split()
        if unit != 'ns/key' or name in result:
            raise ValueError(line)
        result[name] = (float(ns), check)
    return result

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--pairs', type=int, default=12)
    args = parser.parse_args()
    if args.pairs < 2 or args.pairs % 2:
        parser.error('use an even number of pairs')
    paths = [args.before.resolve(), args.after.resolve()]
    hashes = [hashlib.sha256(p.read_bytes()).hexdigest() for p in paths]
    data = {'platform': platform.platform(), 'sha256': hashes, 'pairs': args.pairs,
            'affinity': sorted(os.sched_getaffinity(0)) if hasattr(os,'sched_getaffinity') else None,
            'metric': 'median of 11 timed batches in each process, ns/key', 'cases': {}}
    rows = []
    for i in range(args.pairs):
        pair = [None, None]
        for j in ([1,0] if i%2 else [0,1]):
            pair[j] = read(paths[j])
        before, after = pair
        if before.keys() != after.keys():
            raise ValueError('Different workloads')
        for name in before:
            a, ca = before[name]
            b, cb = after[name]
            if ca != cb:
                raise ValueError('Checksum mismatch in ' + name)
            rows.append((name, i+1, 'BA' if i%2 else 'AB', a, b, ca))
    for name in before:
        samples = [r for r in rows if r[0] == name]
        data['cases'][name] = {
            'before_ns': statistics.median(r[3] for r in samples),
            'after_ns': statistics.median(r[4] for r in samples),
            'median_pair_delta_pct': round(statistics.median(100*(r[4]/r[3]-1) for r in samples), 2)
        }
    args.out.mkdir(exist_ok=True, parents=True)
    with (args.out/'paired.csv').open('w', newline='') as handle:
        writer = csv.writer(handle, lineterminator='\n')
        writer.writerow(['name','pair','order','before_ns','after_ns','checksum'])
        writer.writerows(rows)
    (args.out/'paired.json').write_text(json.dumps(data, indent=2)+'\n')
    print(json.dumps(data, indent=2))

if __name__ == '__main__':
    main()
