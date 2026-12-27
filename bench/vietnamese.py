"""Use an external Vietnamese lexicon as an additional diagnostic.
No dictionary data is loaded by the engine. Inputs use one deterministic
encoding per word, with shape keys adjacent and the tone key last.
"""
import csv
from hashlib import sha256
from pathlib import Path
import subprocess, sys, unicodedata as u

VOWELS = 'aăâeêioôơuưy'
SHAPES = dict(zip(VOWELS + 'đ','a aw aa e ee i o oo ow u uw y dd'.split()))
NUMERIC = dict(zip(VOWELS + 'đ','a a8 a6 e e6 i o o6 o7 u u7 y d9'.split()))
TONES = '\u0301\u0300\u0309\u0303\u0323'

def encode(word, vni=False):
    chars = u.normalize('NFD', word)
    tones = [c for c in chars if c in TONES]
    if len(tones)>1: return None
    plain = u.normalize('NFC',''.join(c for c in chars if c not in TONES))
    if not set(plain) <= set(VOWELS+'đbcdfghjklmnpqrstvwxyz'): return None
    mapping = NUMERIC if vni else SHAPES
    return ''.join(mapping.get(c,c) for c in plain) + (('12345' if vni else 'sfrxj')[TONES.index(tones[0])] if tones else '')

def samples(path):
    rows = path.read_text(encoding='utf-8-sig').splitlines()
    # Avoid inflating the score with pure ASCII identity mappings.
    return sorted(set(w for w in rows if w.isalpha() and w.islower()
                      and not w.isascii() and encode(w)))

def main():
    path = Path(sys.argv[1])
    words = samples(path)
    print('Dictionary SHA-256',sha256(path.read_bytes()).hexdigest())
    for mode in ['telex','vni']:
        keys = [encode(w,mode=='vni') for w in words]
        data = ''.join(k+'\n' for k in keys).encode()
        if len(sys.argv) > 3:
            with Path(sys.argv[3]+'-'+mode+'.csv').open('w', encoding='utf8', newline='') as f:
                writer = csv.writer(f, lineterminator='\n')
                writer.writerow(('input','expected_output'))
                writer.writerows(zip(keys, words, strict=True))
        outputs = subprocess.check_output([sys.argv[2],'--'+mode],input=data).decode().splitlines()
        assert len(outputs) == len(words)
        failures = [(k,v,w) for k,v,w in zip(keys,outputs,words) if v!=w]
        print(mode,len(words)-len(failures), '/',len(words),len(failures),'failed', ' '.join(a+'→'+b+'≠'+c for a,b,c in failures[:55]))
if __name__=='__main__':
    main()
