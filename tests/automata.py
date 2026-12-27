"""Check the local conditions in verify/Trie.lean on compiled C tables.

A state's meaning is its set of accepted suffixes. Reachability, the empty
suffix bit, and all right extensions are checked independently of the trie
builder and its subtree-merging algorithm.
"""
from collections import deque
from pathlib import Path
from subprocess import check_output
import sys
import unicodedata as u

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import phonology as rules

def check(test, message):
    if not test:
        raise ValueError(message)

def machine(lines, language):
    count = int(next(lines))
    rows = [list(map(int, next(lines).split())) for _ in range(count)]
    semantics = {0: frozenset(), 1: frozenset(language)}
    work = deque([0, 1])
    while work:
        q = work.popleft()
        words = semantics[q]
        terminal, *edges = rows[q]
        check(len(edges) == len(rules.ALPHABET), 'missing transition')
        check(terminal == ('' in words), f'accept bit of {q}')
        outgoing = {c: set() for c in rules.ALPHABET}
        for w in words:
            if w:
                outgoing[w[0]].add(w[1:])
        for letter, target in zip(rules.ALPHABET, edges):
            residual = frozenset(outgoing[letter])
            check(0 <= target < count, 'out of range')
            check((target == 0) == (not residual), 'wrong sink')
            if target not in semantics:
                semantics[target] = residual
                work.append(target)
            check(residual == semantics[target], f'inconsistent edge {q}, {letter}')
    check(len(semantics) == count, 'unreachable nodes')
    check(len(set(semantics.values())) == count, 'unmerged equivalent states')
    return count

def main():
    lines = iter(check_output([sys.argv[1]], text=True).splitlines())
    languages = rules.machines()
    for word in languages['final']:
        check(word.translate(rules.FOLD) in languages['prefix'], 'unsafe prefix filter')
    for name in ('prefix', 'final'):
        n = machine(lines, languages[name])
        print(name, len(languages[name]), 'spellings,', n, 'states,', n*len(rules.ALPHABET), 'edges')
    # Independent Unicode construction: enumerate just ordinary ASCII letters,
    # đ/Đ and the canonical precomposed Vietnamese vowels.
    expected = {}
    for c in rules.ALPHABET:
        plain = rules.ALPHABET.index(c.translate(rules.FOLD))
        for case in (c, c.upper()):
            tones = ['', '\u0301', '\u0300', '\u0309', '\u0303', '\u0323'] if c in 'aăâeêioôơuưy' else ['']
            for i, accent in enumerate(tones):
                cp = ord(u.normalize('NFC', case + accent))
                expected[cp] = (plain, rules.ALPHABET.index(c), i)
    for cp in range(0x1efa):
        actual = tuple(map(int, next(lines).split()))
        check(actual == expected.get(cp, (rules.WIDTH, rules.WIDTH, 0)), f'U+{cp:04X}')
    check(next(lines, None) is None, 'trailing output')

if __name__ == '__main__':
    main()
