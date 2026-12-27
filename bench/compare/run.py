#!/usr/bin/env python3
"""Compare SKey with a pinned local checkout of XKey. No network access."""
import argparse
from collections import defaultdict
import csv
import hashlib
import io
import json
import os
from pathlib import Path
import platform
import shutil
import statistics
import subprocess
import sys
import tempfile
import unicodedata

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
REV = 'ee58205e94e55cc68cd9e14d15aa367b679482d2'
ENGINE_SHA = '66afa0dcd2405f84cb952cb1b31e2999c1c008f0fdeeddc0bfc09a82eb294277'
CSV_SHA = 'cb379cd21ba4eeb87021899d6c4701292ae13a880d124575f1fe88996ed321ef'


def content_hash(paths, root):
    digest = hashlib.sha256()
    for p in paths:
        digest.update((p.relative_to(root).as_posix() + '\0').encode())
        digest.update(p.read_bytes())
    return digest.hexdigest()


def original_files(root):
    core = root / 'XKey/Core'
    engine = core / 'Engine'
    models = core / 'Models'
    files = sorted(engine.glob('VNEngine*.swift'))
    files += [engine / (n+'.swift') for n in (
        'TypingBuffer', 'VNWordBuffer', 'MacroManager', 'SmartSwitchManager',
        'VietnameseData', 'VNDictionaryManager', 'ConvertTool', 'InputProcessor')]
    files += [models / (n+'.swift') for n in (
        'VNCharacter', 'VNCharacterMap', 'VowelSequenceValidator')]
    files += [root / 'Shared/InputSession/DictionaryRuntime.swift',
              root / 'XKey/EventHandling/KeyCodeToCharacter.swift']
    if content_hash(files, root) != ENGINE_SHA:
        raise SystemExit('Unexpected XKey inputs. Use a clean checkout of ' + REV)
    return files


def adapt(f, dest):
    # Do not change the input or composition algorithms. Keep the real dictionary
    # manager, but point the unavailable App Group at an empty local directory.
    text = f.read_text(encoding='utf8')
    text = text.replace('import Cocoa\n', '').replace('import AppKit\n', '')
    if f.name == 'MacroManager.swift':
        text = 'import CoreFoundation\n' + text
    if f.name == 'VNDictionaryManager.swift':
        text = 'import FoundationNetworking\n' + text
    if f.name == 'VNEngine.swift':
        first = text.index('    func debugReadWordBeforeCursor() {')
        last = text.index('    /// Convert HookState to ProcessResult', first)
        text = (text[:first] + '    func debugReadWordBeforeCursor() { '
                'fatalError("AX debugging unsupported") }\n\n' + text[last:])
    path = dest / f.name
    path.write_text(text, encoding='utf8')
    return path


def tool(key, default):
    exe = shutil.which(os.environ.get(key, default))
    if not exe:
        raise SystemExit('Missing ' + default + '. Set ' + key + ' to its path.')
    version = subprocess.check_output([exe, '--version'], text=True)
    return exe, version.splitlines()[0]


def compile_engine(inputs, swc, version, harness, cache):
    key = hashlib.sha256((version + swc + ENGINE_SHA + harness).encode()).hexdigest()
    obj = cache / ('swift-' + key + '.o')
    if not obj.is_file():
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            files = sorted(adapt(f, Path(tmp)) for f in inputs)
            target = Path(tmp) / 'SwiftBench.o'
            subprocess.run([swc, '-swift-version', '5', '-O', '-whole-module-optimization',
                '-import-objc-header', HERE/'Bench.h', '-emit-object', '-module-name',
                'SwiftBench', *files, HERE/'Shim.swift', HERE/'main.swift', '-o', target],
                check=True)
            target.replace(obj)
    return obj


def build_c(sk, swc, cc, swift_obj, out):
    flags = ['-std=c11', '-O3', '-DNDEBUG', '-I', sk/'include']
    objects = []
    for source in sorted((sk/'src').glob('*.c')):
        obj = out / (source.name+'.o')
        subprocess.run([cc, *flags, '-c', source, '-o', obj], check=True)
        objects.append(obj)
    bridge = out / 'Bench.o'
    subprocess.run([cc, *flags, '-c', HERE/'Bench.c', '-o', bridge], check=True)
    subprocess.run([cc, *flags, HERE/'replay.c', *objects, '-o', out/'replay'], check=True)
    subprocess.run([swc, swift_obj, *objects, bridge, '-o', out/'runner'], check=True)


def dataset(args):
    source = args.lines or args.csv or args.xkey/'XKeyTests/Resources/telex_test_suite.csv'
    data = source.read_bytes()
    checksum = hashlib.sha256(data).hexdigest()
    if not args.lines and not args.csv and checksum != CSV_SHA:
        raise SystemExit('XKey corpus hash mismatch. Use --csv to test a custom file.')
    if args.lines:
        rows = [dict(input=s) for s in data.decode('ascii').splitlines()]
    else:
        parsed = csv.DictReader(io.StringIO(data.decode('utf-8-sig'), newline=''))
        if not {'input','expected_output'}.issubset(parsed.fieldnames or []):
            raise SystemExit('CSV requires input and expected_output.')
        rows = list(parsed)
    if not rows or any(any(not ' ' <= c <= '~' for c in r['input']) for r in rows):
        raise SystemExit('Expected at least one row of printable ASCII keys.')
    return rows, checksum


def timings(text, nkeys):
    runs = defaultdict(list)
    for item in csv.DictReader(io.StringIO(text)):
        runs[item['name']].append(item)
    expected = {'skey-word','xkey-word','skey-corpus','xkey-corpus',
                'xkey-prepared','xkey-prepared-override'}
    if set(runs) != expected:
        raise ValueError('Incomplete timing report')
    stats = {}
    for group, samples in runs.items():
        times = [float(s['ns_per_key']) for s in samples]
        keys = 20_000 if group.endswith('-word') else nkeys
        checksums = {int(s['checksum']) for s in samples}
        if len(samples) != 5 or len(checksums) != 1 or any(int(s['nkeys']) != keys for s in samples):
            raise ValueError('Inconsistent results for ' + group)
        stats[group] = dict(keys=keys, checksum=checksums.pop(),
                            min_ns=min(times), median_ns=statistics.median(times),
                            max_ns=max(times))
    if stats['xkey-corpus']['checksum'] != stats['xkey-prepared-override']['checksum']:
        raise ValueError('Prepared events changed XKey behavior.')
    return stats


def accuracy(rows, xkeys, skeys):
    normalize = lambda word: unicodedata.normalize('NFC', word)
    results = defaultdict(lambda: dict(rows=0, same=0, xkey=0, skey=0, both=0))
    for row, x, v in zip(rows, xkeys, skeys, strict=True):
        x, v = normalize(x), normalize(v)
        group = row.get('expected_behavior') or 'all'
        entry = results[group]
        entry['rows'] += 1
        entry['same'] += x == v
        if 'expected_output' not in row:
            continue
        valid = normalize(row['expected_output']).split(' / ')
        entry['xkey'] += x in valid
        entry['skey'] += v in valid
        entry['both'] += x in valid and v in valid
    if 'expected_output' not in rows[0]:
        return {k: {t: v[t] for t in ('rows', 'same')} for k,v in results.items()}
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xkey', required=True, type=Path, help='Local XKey source ' + REV)
    parser.add_argument('--skey', type=Path, default=ROOT)
    parser.add_argument('--out', type=Path, default=ROOT/'build/compare')
    parser.add_argument('--accuracy-only', action='store_true')
    parser.add_argument('--vni', action='store_true',
                        help='Use VNI for both engines. Requires --csv and implies --accuracy-only.')
    sources = parser.add_mutually_exclusive_group()
    sources.add_argument('--lines', type=Path, help='One unlabelled ASCII input per line.')
    sources.add_argument('--csv', type=Path, help='CSV with input, expected_output and optional expected_behavior.')
    args = parser.parse_args()
    if args.vni:
        if not args.csv:
            parser.error('--vni requires --csv with labelled VNI inputs')
        args.accuracy_only = True
    if sys.platform != 'linux':
        raise SystemExit('This adaptation targets Linux. Use Xcode on macOS.')
    swc, swift_version = tool('SWIFTC', 'swiftc')
    cc, c_version = tool('CC', 'clang')
    sk = args.skey.resolve()
    out = args.out.resolve()
    cache = ROOT/'build/compare-cache'
    for path in (out, cache):
        path.mkdir(exist_ok=True, parents=True)
    rows, checksum = dataset(args)
    inputs = original_files(args.xkey)
    harness = content_hash(sorted(f for f in HERE.iterdir()
        if f.suffix in {'.swift', '.py', '.c', '.h'}), HERE)
    core = sorted([*sk.glob('src/*.[ch]'), *sk.glob('src/*.inc'), sk/'include/skey.h'])
    start_sha = content_hash(core, sk)
    swift_obj = compile_engine(inputs, swc, swift_version, harness, cache)
    build_c(sk, swc, cc, swift_obj, out)
    if content_hash(core, sk) != start_sha:
        raise SystemExit('C sources changed during build. Run again.')
    keys = ''.join(r['input']+'\n' for r in rows).encode('ascii')
    (out/'inputs.txt').write_bytes(keys)
    method_flags = ['--vni'] if args.vni else []
    cli = subprocess.run([out/'replay', *method_flags], input=keys, stdout=subprocess.PIPE, check=True)
    if not cli.stdout.endswith(b'\n'):
        raise ValueError('Missing final C boundary.')
    skeys = cli.stdout.decode('utf8').split('\n')[:-1]
    (out/'skey.json').write_text(json.dumps(skeys, ensure_ascii=False), encoding='utf8')
    modes = ['accuracy'] if args.accuracy_only else ['accuracy','perf']
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        proc = subprocess.run([out/'runner', out/'inputs.txt', *modes, *method_flags], cwd=tmp, check=True,
                              capture_output=True, text=True)
        raw = (Path(tmp)/'outputs.json').read_bytes()
    xkeys = json.loads(raw)
    (out/'xkey.json').write_bytes(raw)
    result = dict(method='vni' if args.vni else 'telex',
                  xkey=REV, xkey_sha256=ENGINE_SHA, corpus_sha256=checksum,
                  skey_sha256=start_sha, harness_sha256=harness,
                  swift=swift_version, c=c_version, platform=platform.platform(),
                  rows=len(rows), keys=len(keys), accuracy=accuracy(rows,xkeys,skeys))
    raw_path = out/'raw.csv'
    if args.accuracy_only:
        raw_path.unlink(missing_ok=True)
    else:
        raw_path.write_text(proc.stdout, encoding='utf8')
        result['timing'] = timings(proc.stdout, len(keys))
    report = json.dumps(result, indent=2, ensure_ascii=False)
    (out/'summary.json').write_text(report+'\n', encoding='utf8')
    print(report)


if __name__ == '__main__':
    main()
