"""Paired replay on the next twelve stress traces from a prepared R35 holdout."""
import argparse
import random
import shutil
from pathlib import Path

from benchmark_r35_holdout import directions, run
from summarize_r35_holdout import read


def replay(sample, output, baseline, candidate):
    previous = {r['name'] for r in read(sample/'sample.tsv')}
    ranked = sorted(((sum(int(r['crossings']) for r in read(f)), f.parent.name)
                     for f in sample.glob('*/pilot.tsv')), reverse=True)
    if len(ranked) != 183 or len(previous) != 72 or any(n in previous for _, n in ranked[12:24]):
        raise ValueError('Expected the complete original R35 holdout and unused ranks 13–24')
    output.mkdir(exist_ok=False)
    rng = random.Random(20261214)
    pairs = {'planar': [], 'sphere': [], 'dbc': []}
    for i, (_, name) in enumerate(ranked[12:24]):
        folder = output/name
        folder.mkdir()
        shutil.copyfile(sample/name/'input.xyz', folder/'input.xyz')
        seed = rng.getrandbits(32)
        (folder/'seed.txt').write_text(str(seed)+'\n')
        path = folder/'directions.txt'
        directions(path, 12, rng)
        subset = folder/'dbc.txt'
        subset.write_text(''.join(path.read_text().splitlines(True)[:3]))
        builds = [('base', baseline), ('new', candidate)]
        if i % 2:
            builds.reverse()
        for mode, results in pairs.items():
            inputs = subset if mode == 'dbc' else path
            runs = {label: run(exe, folder, mode, seed, inputs, folder/f'{mode}-{label}.tsv')
                    for label, exe in builds}
            for a, b in zip(runs['base'], runs['new']):
                for row in (a, b):
                    if row['status'] not in ('ok', 'timeout', 'dbc_limit', 'limit') or (
                            (row['status']=='ok') != bool(row['polynomial'].strip())):
                        raise ValueError(f'Invalid result on {name} {mode}')
                if a['status']==b['status']=='ok' and a['polynomial'] != b['polynomial']:
                    raise ValueError(f"Invariant mismatch on {name} {mode} {a['direction']}")
                results.append((a, b))
    print('mode attempts common gained lost baseline_s candidate_s')
    for mode, results in pairs.items():
        common = sum(a['status']==b['status']=='ok' for a, b in results)
        gained = sum(a['status']!='ok' and b['status']=='ok' for a, b in results)
        lost = sum(a['status']=='ok' and b['status']!='ok' for a, b in results)
        times = [sum(float(pair[j]['poly_s']) for pair in results) for j in (0, 1)]
        print(mode, len(results), common, gained, lost, *(round(t, 4) for t in times))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('sample', 'output', 'baseline', 'candidate'):
        parser.add_argument('--'+arg, type=lambda s: Path(s).resolve(), required=True)
    replay(**vars(parser.parse_args()))
