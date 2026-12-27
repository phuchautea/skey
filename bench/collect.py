"""Run three independent, interleaved five-trial comparisons. Linux only."""
from pathlib import Path
from statistics import median
from collections import defaultdict
from hashlib import sha256
from argparse import ArgumentParser
import csv
import json
import os
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent

def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--xkey', type=Path, required=True, help='Clean local checkout of the pinned XKey commit')
    parser.add_argument('--out', type=Path, default=ROOT/'build/results')
    parser.add_argument('--dictionary', type=Path, help='External vi-DauCu.dic, for additional checks only')
    parser.add_argument('--cpu', type=int, help='Pin process and children to this logical CPU')
    parser.add_argument('--baseline', type=Path, help='Optional checkout of SKey 0.1 for comparison')
    args = parser.parse_args()
    if args.cpu is not None:
        os.sched_setaffinity(0, {args.cpu})
    base = args.out.resolve()
    base.mkdir(exist_ok=True, parents=True)
    results = base/'evidence'
    results.mkdir(exist_ok=False)
    def run(name, *options):
        target = base/name
        subprocess.run([sys.executable,HERE/'compare/run.py','--out',target,
                        '--xkey',args.xkey,*options],check=True,stdout=subprocess.DEVNULL)
        data = json.loads((target/'summary.json').read_text())
        data['output_sha256'] = {key: sha256((target/(key+'.json')).read_bytes()).hexdigest()
                                 for key in ['xkey','skey']}
        print(name, data['accuracy'], flush=True)
        return data
    samples, runs = defaultdict(list), []
    with (results/'raw.csv').open('w',newline='') as f:
        writer = csv.writer(f,lineterminator='\n')
        writer.writerow(['process','lane','nkeys','ns_per_key','checksum'])
        for i in range(1,4):
            name = f'run-{i}'
            summary = run(name)
            del summary['timing']
            if runs and summary != runs[0]:
                raise RuntimeError('Input, build or output drift between trials')
            runs.append(summary)
            with (base/name/'raw.csv').open() as rows:
                for row in csv.DictReader(rows):
                    writer.writerow([i,*row.values()])
                    samples[row['name']].append(float(row['ns_per_key']))
    final = runs[0]
    final['batch_ns_per_key'] = {k: dict(n=len(v), minimum=min(v), median=median(v), maximum=max(v))
                                  for k,v in samples.items()}
    final['cpu_affinity'] = sorted(os.sched_getaffinity(0))
    final['cpu'] = next((s.split(':',1)[1].strip() for s in Path('/proc/cpuinfo').read_text().splitlines()
                         if s.startswith('model name')), 'unknown')
    print(final['batch_ns_per_key'])
    def save(name, result):
        (results/(name+'.json')).write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n')
    save('telex',final)
    if args.baseline:
        baseline = run('v01','--accuracy-only','--skey',args.baseline)
        if baseline['output_sha256']['xkey'] != final['output_sha256']['xkey']:
            raise RuntimeError('Inconsistent XKey baseline')
        save('baseline',baseline)
    if args.dictionary:
        checksum = sha256(args.dictionary.read_bytes()).hexdigest()
        if checksum != '35704d9dcad090b1d3cda33f1c789fbce85f1e4ad20acf135e2313cfa02984af':
            raise RuntimeError('Dictionary changed, inspect it before comparing')
        subprocess.run([sys.executable,HERE/'vietnamese.py',args.dictionary,
                        ROOT/'build/release/skey-cli',base/'dictionary'],check=True)
        for mode in ('telex','vni'):
            result = run('dict-'+mode, '--csv',base/('dictionary-'+mode+'.csv'),
                         '--accuracy-only', *(['--vni'] if mode == 'vni' else []))
            result['dictionary_sha256'] = checksum
            save('dictionary-'+mode,result)

if __name__ == '__main__':
    main()
