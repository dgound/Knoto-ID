"""Reproducible out-of-sample replay. All private inputs and outputs stay under --work."""
import argparse
import csv
import hashlib
import itertools
import math
import random
import subprocess
import zipfile
from pathlib import Path


def directions(path, count, rng):
    with path.open('x') as out:
        for _ in range(count):
            z = rng.uniform(-1, 1)
            phi = rng.random() * math.tau
            radius = math.sqrt(1 - z*z)
            print(radius*math.cos(phi), radius*math.sin(phi), z, file=out)


def run(binary, folder, mode, seed, directions_file, result):
    with result.open('x') as output, result.with_suffix('.log').open('x') as log:
        subprocess.run([binary, folder/'input.xyz', directions_file, mode, str(seed)],
                       stdout=output, stderr=log, check=True, cwd=folder, timeout=150)
    with result.open() as stream:
        rows = list(csv.DictReader(stream, delimiter='\t'))
    expected = len(directions_file.read_text().splitlines())
    if [int(row['direction']) for row in rows] != list(range(1, expected+1)):
        raise ValueError(f'Incomplete results in {result}')
    return rows


def prepare(args):
    rng = random.Random(20261213)
    inputs = args.bintu/'inputs'
    work = args.work
    work.mkdir(exist_ok=False)
    with (inputs/'variants.csv').open() as f:
        hashes = {(int(row['chromosome_id']), int(row['radius_nm']), int(row['replicate'])):
                  row['coordinate_sha256'] for row in csv.DictReader(f)}
    # Hold out entire source traces, including all replicates and radii.
    ids = sorted({k[0] for k in hashes} - {15, 433, 1190, 2257, 2273, 85})
    rng.shuffle(ids)
    sample, scores = [], []
    for i, trace in enumerate(ids):
        radius = [150, 500, 800, 1000][i%4] if i < 48 else 1000
        rep = rng.randint(1, 10)
        name = f'chr{trace:04}_r{radius}_rep{rep:02}'
        folder = work/name
        folder.mkdir()
        data = (inputs/f'chr{trace:04}'/f'r{radius}_rep{rep:02}.xyz').read_bytes()
        if hashlib.sha256(data).hexdigest() != hashes[trace, radius, rep]:
            raise ValueError(f'Input digest mismatch at {name}')
        (folder/'input.xyz').write_bytes(data)
        if i < 48:
            sample.append(('broad', name))
        else:
            directions(folder/'pilot.txt', 6, rng)
            rows = run(args.base, folder, 'screen', rng.getrandbits(32),
                       folder/'pilot.txt', folder/'pilot.tsv')
            scores.append((sum(int(r['crossings']) for r in rows), name))
    for n in (20, 30, 40):
        with zipfile.ZipFile(args.random/'chunks'/f'n{n}_c001.zip') as archive:
            for i in range(25, 29):
                name = f'n{n}_chain{i}'
                folder = work/name
                folder.mkdir()
                (folder/'input.xyz').write_bytes(archive.read(f'chain_{i:05}/input.xyz'))
                sample.append(('broad', name))
    sample.extend(('stress', name) for _, name in sorted(scores, reverse=True)[:12])
    rng.shuffle(sample)
    with (work/'sample.tsv').open('x') as f:
        print('group','name','seed',sep='\t',file=f)
        for group, name in sample:
            folder = work/name
            directions(folder/'directions.txt', 40 if group=='broad' else 24, rng)
            print(group, name, rng.getrandbits(32), sep='\t', file=f)


def measure(args):
    with (args.work/'sample.tsv').open() as f:
        sample = list(csv.DictReader(f, delimiter='\t'))
    # Rotate all six orders within each stratum. DBC and ray closures
    # bypass adaptive scheduling and need just the two end builds.
    for mode in args.modes:
        for group in ('broad', 'stress'):
            engines = ('base', 'storage', 'full') if mode in ('planar','sphere') else ('base','full')
            orders = list(itertools.permutations(engines))
            cases = [r for r in sample if r['group']==group]
            for i, row in enumerate(cases):
                folder = args.work/row['name']
                path = folder/'directions.txt'
                if mode in ('rays', 'dbc'):
                    subset = folder/(mode+'.txt')
                    count = {'rays':(20,10), 'dbc':(4,2)}[mode][group=='stress']
                    subset.write_text(''.join(path.read_text().splitlines(True)[:count]))
                    path = subset
                for label in orders[i % len(orders)]:
                    rows = run(getattr(args, label),folder,mode,row['seed'],path,folder/f'{mode}-{label}.tsv')
                    print(group, mode, row['name'], label, len(rows),
                          sum(r['status']!='ok' for r in rows),
                          round(sum(float(r['poly_s']) for r in rows),5),flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for arg in ('work','base','storage','full','bintu','random'):
        p.add_argument('--'+arg,type=lambda s: Path(s).resolve(),required=True)
    p.add_argument('--prepare', action='store_true')
    p.add_argument('--modes',nargs='*',choices=['planar','sphere','rays','dbc'],
                   default=['planar','sphere','rays','dbc'])
    opts = p.parse_args()
    if opts.prepare:
        prepare(opts)
    measure(opts)
