"""Interleave the old and new static libraries on the exact pinned corpus."""
from pathlib import Path
import argparse
import csv
import hashlib
import json
import os
import statistics
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("baseline", type=Path, help="0.4 checkout with out/libskey.a")
parser.add_argument("current", type=Path, help="0.5 build directory with libskey.a")
parser.add_argument("comparison", type=Path, help="bench/compare/run.py output")
parser.add_argument("out",type=Path)
args = parser.parse_args()
data = (args.comparison / 'inputs.txt').read_bytes()
summary = json.loads((args.comparison / 'summary.json').read_text())
if len(data) != summary['keys'] or data.count(b'\n') != summary['rows']:
    raise ValueError('wrong input corpus')
options = {'simple1': 1, 'simple2': 2, 'spell_off': 4, 'restore_off': 8, 'strict': 16, 'fjwz': 32}
report = {'input_sha256': hashlib.sha256(data).hexdigest(), 'binary_sha256': {},
          'affinity': sorted(os.sched_getaffinity(0)), 'core': {}}
rows = []
with tempfile.TemporaryDirectory() as tmp:
    for name, include, lib in [('before',args.baseline,args.baseline/'out'),
                               ('after',root,args.current),('policy',root,args.current)]:
        exe = Path(tmp)/name
        subprocess.run([os.getenv('CC', 'clang'), '-std=c11', '-O3', '-DNDEBUG',
                        *(['-DSK_OPTIONAL'] if name=='policy' else []),
                        '-I',include/'include',root/'bench/policies.c',lib/'libskey.a',
                        '-o',exe],check=True)
        report['binary_sha256'][name] = hashlib.sha256(exe.read_bytes()).hexdigest()
    for i in range(24):
        order = ['before','after'] if i % 2 == 0 else ['after','before']
        # Rotate policy order after each timed pair. No comparison of output
        # equality between intentionally different composition rules.
        if i<12:
            names = list(options)
            order.extend(names[i%len(names):] + names[:i%len(names)])
        for name in order:
            exe = Path(tmp)/('policy' if name in options else name)
            line = subprocess.check_output([exe,str(options.get(name,0))],input=data)
            n, warm, check, wall, cpu = line.decode().strip().split(',')
            if int(n)!=len(data)*20: raise ValueError('unexpected count')
            if name not in options and int(warm)!=summary['timing']['skey-corpus']['checksum']:
                raise ValueError('corpus checksum changed')
            rows.append([name, i+1, n, warm, check, float(wall), float(cpu)])
for name in ['before','after',*options]:
    runs=[r for r in rows if r[0]==name]
    if len(set(r[4] for r in runs)) != 1: raise ValueError('checksum changed')
    report['core'][name]={'batches':len(runs),'keys_per_batch':int(runs[0][2]),
                         'wall_ns':statistics.median(r[5] for r in runs),
                         'cpu_ns':statistics.median(r[6] for r in runs)}
args.out.mkdir(exist_ok=True,parents=True)
with (args.out/'policies.csv').open('w',newline='') as f:
    writer=csv.writer(f,lineterminator='\n')
    writer.writerow(['name','pair','nkeys','warmup_checksum','checksum','wall_ns','cpu_ns'])
    writer.writerows(rows)
(args.out/'policies.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
