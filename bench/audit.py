"""Recompute accuracy from the saved outputs. Keep the XKey CSV untouched.
Also report a separate, spelling-style tolerant metric on the extra lexicon."""
from collections import Counter, defaultdict
from pathlib import Path
import csv
import hashlib
import json
import statistics
import sys
from unicodedata import normalize
from vietnamese import TONES

def variant(w):
    """Allow only the same tone moving within an open oa, oe or uy pair."""
    w = normalize('NFC', w)
    if len(w) < 2:
        return w
    rest = normalize('NFD',w[-2:])
    vowels = ''.join(c for c in rest if c not in TONES)
    tones = ''.join(c for c in rest if c in TONES)
    if vowels in ('oa','oe','uy') and len(tones)==1 and not (vowels=='uy' and w[:-2].endswith('q')):
        return normalize('NFC', w[:-2]+vowels+tones)
    return w

def read(p):
    return json.loads(p.read_text(encoding='utf8'))

def audit(directory, dataset, report):
    if hashlib.sha256(dataset.read_bytes()).hexdigest() != report['corpus_sha256']:
        raise ValueError('CSV changed')
    with dataset.open(newline='',encoding='utf-8-sig') as f:
        rows = list(csv.DictReader(f))
    x, v = (read(directory / (name+'.json')) for name in ['xkey','skey'])
    for name, digest in report['output_sha256'].items():
        if hashlib.sha256((directory/(name+'.json')).read_bytes()).hexdigest() != digest:
            raise ValueError('Output changed')
    hits, tolerant = Counter(), Counter()
    conflicts = defaultdict(set)
    for row,a,b in zip(rows, x, v, strict=True):
        ok = set(normalize('NFC',row['expected_output']).split(' / '))
        conflicts[row['input']].add(tuple(sorted(ok)))
        a, b = normalize('NFC',a), normalize('NFC',b)
        def vote(p, q):
            return 'both' if p and q else 'xkey_only' if p else 'skey_only' if q else 'neither'
        hits[vote(a in ok,b in ok)] += 1
        if 'expected_behavior' not in row:
            allowed = {variant(word) for word in ok}
            tolerant[vote(variant(a) in allowed, variant(b) in allowed)] += 1
    for name in ('xkey','skey'):
        if hits['both']+hits[name+'_only'] != sum(x[name] for x in report['accuracy'].values()):
            raise ValueError('Accuracy mismatch')
    return dict(rows=len(rows),conflicting_inputs=sum(len(s)>1 for s in conflicts.values()),
                strict=dict(hits),open_pair_variants=dict(tolerant))

def main():
    base = Path(sys.argv[1])
    evidence = base/'evidence'
    xkey = Path(sys.argv[2])/'XKeyTests/Resources/telex_test_suite.csv'
    report = read(evidence/'telex.json')
    verified = [audit(base/f'run-{i}',xkey,report) for i in (1,2,3)]
    if not verified[0] == verified[1] == verified[2]:
        raise ValueError('Replay instability')
    results = {'telex':verified[0]}
    for mode in ['telex','vni']:
        label = 'dictionary-'+mode
        if (evidence/(label+'.json')).exists():
            results[label] = audit(base/('dict-'+mode),base/(label+'.csv'),read(evidence/(label+'.json')))
    samples = defaultdict(list)
    with (evidence/'raw.csv').open() as f:
        for r in csv.DictReader(f):
            samples[r['lane']].append(float(r['ns_per_key']))
    for lane,stats in report['batch_ns_per_key'].items():
        measured = samples[lane]
        if len(measured)!=15 or statistics.median(measured)!=stats['median']:
            raise ValueError('Timing mismatch')
    s = json.dumps(results,indent=2)+'\n'
    (evidence/'paired.json').write_text(s, encoding='utf8')
    print(s)

if __name__ == '__main__':
    main()
