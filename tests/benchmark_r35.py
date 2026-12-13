"""Replay a fixed R35 sample. Keep all coordinates and native outputs in --work."""
import argparse
import csv
import json
import re
import shutil
import subprocess
import time
import zipfile
from pathlib import Path


def cases(args):
    for n in (6, 20, 40):
        name = f'n{n:02}_c000'
        with zipfile.ZipFile(args.random / 'chunks' / (name + '.zip')) as archive:
            seed = re.search(rb'seed: (\d+)', archive.read('chain_00000/native.log'))[1]
            yield name, 'knotoid', int(seed), archive.read('chain_00000/input.xyz'), args.random
    for case in ('chr2257/r950_rep05', 'chr0015/r950_rep10', 'chr0433/r950_rep01',
                 'chr2273/r950_rep10', 'chr1190/r950_rep09'):
        for mode in ('closure', 'knotoid'):
            meta = json.loads((args.bintu / 'raw_results' / (case + '_' + mode + '.json')).read_text())
            yield case.replace('/', '_'), mode, meta['native_seed'], (args.bintu / 'inputs' / (case + '.xyz')).read_bytes(), args.bintu


def run(args):
    out = args.work / args.label
    out.mkdir(parents=True, exist_ok=False)
    for name, mode, seed, xyz, root in cases(args):
        key = name + '_' + mode
        folder = out / key
        folder.mkdir()
        (folder / 'input.xyz').write_bytes(xyz)
        shutil.copyfile(root / 'inputs/projections_100_weighted.txt', folder / 'projections.txt')
        opts = ['--closure-method=rays'] if mode == 'closure' else [
            '--closure-method=open', '--planar', '--arrow-polynomial']
        cmd = [str(args.binary.resolve()), 'input.xyz', *opts, '--pass-moves', '--timeout=1',
               '--polynomial-method=auto', '--names-db=internal', f'--seed={seed}',
               '--projections-list=projections.txt', '--output=distribution.tsv',
               '--output-diagram=directions.tsv', '--output-diagram-format=gauss']
        with (folder / 'native.log').open('w') as log:
            start = time.monotonic()
            subprocess.run(cmd, cwd=folder, stdout=log, stderr=log, check=True, timeout=600)
            elapsed = time.monotonic() - start
        rows = read(folder)
        (folder / 'time.json').write_text(json.dumps(dict(seconds=elapsed, seed=seed)))
        print(key, round(elapsed, 3), sum(unresolved(r) for r in rows), flush=True)


def read(folder):
    with (folder / 'directions.tsv').open() as f:
        rows = list(csv.reader(f, delimiter='\t'))[1:]
    # The 2.1.1 CLI writes a zero in the direction row on a timeout.
    # Cross-check those rows against the weighted TIMEOUT histogram entry.
    weights = [float(l.split()[3]) for l in (folder / 'projections.txt').read_text().splitlines()]
    assert len(rows) == len(weights) == 100
    assert all(len(r) == 6 and r[4] != 'failed_projection' for r in rows)
    with (folder / 'distribution.tsv').open() as f:
        timed = sum(float(r[0]) for r in csv.reader(f, delimiter='\t') if r[-1] == 'TIMEOUT')
    actual = sum(w for r, w in zip(rows, weights) if unresolved(r)) / sum(weights)
    assert abs(timed - actual) < 1e-7, (folder, timed, actual)
    return rows


def unresolved(row):
    return row[4].strip() in ('0', 'TIMEOUT', 'RESOURCE_LIMIT', 'failed_projection', '')


def compare(args):
    """Check every direction, then retry newly recovered results with the old engine."""
    files = sorted((args.work / args.label).glob('*/time.json'))
    assert len(files) == 13, 'incomplete R35 benchmark'
    print('case old_s new_s old_timeout new_timeout shared gained lost verified_gains')
    references = {}
    if args.chr1190_references:
        # Merge the previously evaluated ordinary diagrams by projection.
        for filename in args.chr1190_references:
            with filename.open() as f:
                for index, poly, gauss in csv.reader(f, delimiter='\t'):
                    if poly.strip() not in ('0', 'TIMEOUT'):
                        item = (poly, gauss)
                        assert references.setdefault(int(index), item) == item
        assert set(references) == set(range(1, 101))
    for current in files:
        folder = current.parent
        previous = args.work / args.compare / folder.name
        for name in ('input.xyz', 'projections.txt'):
            assert (previous / name).read_bytes() == (folder / name).read_bytes()
        old, new = read(previous), read(folder)
        timings = [json.loads((d / 'time.json').read_text()) for d in (previous, folder)]
        assert timings[0]['seed'] == timings[1]['seed']
        seconds = [t['seconds'] for t in timings]
        verified = shared = lost = gained = 0
        limited = []
        for i, (a, b) in enumerate(zip(old, new), 1):
            assert a[:3] == b[:3], (folder, i, 'projection')
            if not args.adaptive or folder.name.endswith('_closure'):
                assert a[5:] == b[5:], (folder, i, 'diagram')
            reference = references.get(i) if folder.name == 'chr1190_r950_rep09_knotoid' else None
            if reference and not unresolved(b):
                assert reference == (b[4], a[5]), (folder, i, 'saved reference')
            if not unresolved(a) and not unresolved(b):
                assert a[3:5] == b[3:5], (folder, i, 'polynomial or name')
                shared += 1
            elif not unresolved(a):
                lost += 1
            elif not unresolved(b):
                gained += 1
                if reference:
                    verified += 1
                    continue
                options = (['--closure-method=direct'] if folder.name.endswith('_closure')
                           else ['--planar', '--arrow-polynomial'])
                cmd = [str(args.binary.resolve()), '--input-format=gauss', '--no-diagram-simplification',
                       '--polynomial-method=frontier', '--timeout=4', *options, '-']
                retry = subprocess.run(cmd, input=b[5] + '\n', capture_output=True, text=True,
                                       check=True, timeout=30)
                poly = retry.stdout.split('Polynomial:')[-1].strip()
                if poly != 'TIMEOUT':
                    assert poly == b[4].strip(), (folder, i, 'retry')
                    verified += 1
                else:
                    limited.append(i)
        (folder / 'retry_limits.json').write_text(json.dumps(limited))
        print(folder.name, *(round(t, 3) for t in seconds), sum(map(unresolved, old)),
              sum(map(unresolved, new)), shared, gained, lost, verified, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compare', help='baseline label, with --binary pointing to the baseline')
    for arg in ('work', 'binary'):
        parser.add_argument('--' + arg, type=Path, required=True)
    parser.add_argument('--label', required=True)
    parser.add_argument('--adaptive', action='store_true',
                        help='allow a different protected open diagram for a projection')
    parser.add_argument('--chr1190-references', type=Path, nargs='+',
                        help='previous chr1190 TSVs with index, polynomial and baseline Gauss code')
    parser.add_argument('--bintu', type=Path)
    parser.add_argument('--random', type=Path)
    args = parser.parse_args()
    if args.compare:
        compare(args)
    elif args.bintu and args.random:
        run(args)
    else:
        parser.error('replay requires --bintu and --random')
