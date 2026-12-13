"""Paired, curve-clustered comparisons of benchmark_r35_holdout.py output."""
import argparse
import collections
import csv
import itertools
import math
import random
from pathlib import Path


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter='\t'))


def quantile(values, q):
    return sorted(values)[math.ceil(q * len(values)) - 1] if values else math.nan


def cohort(root, group, mode):
    engines = ('base', 'storage', 'full') if mode in ('planar','sphere') else ('base','full')
    counts = {'planar':(40,24), 'sphere':(40,24), 'dbc':(4,2), 'rays':(20,10)}
    size = counts[mode][group=='stress']
    curves = [r['name'] for r in read(root/'sample.tsv') if r['group']==group]
    if len(set(curves)) != len(curves) or len(curves) != (60 if group=='broad' else 12):
        raise ValueError('Incomplete or duplicated sample')
    data = []
    for name in curves:
        runs = {engine:read(root/name/f'{mode}-{engine}.tsv') for engine in engines}
        for engine, rows in runs.items():
            if [int(row['direction']) for row in rows]!=list(range(1, size+1)):
                raise ValueError(f'Missing directions in {name} {engine} {mode}')
        for i in range(size):
            rows = {k:v[i] for k,v in runs.items()}
            if len({row['adaptive'] for row in rows.values()})!=1:
                raise ValueError(f'Eligibility differs at {name} {mode} {i+1}')
            for row in rows.values():
                if row['status'] not in ('ok','timeout','limit','dbc_limit'):
                    raise ValueError('Unexpected status')
                if (row['status']=='ok') != bool(row['polynomial'].strip()):
                    raise ValueError('Status and polynomial disagree')
            results = {row['polynomial'] for row in rows.values() if row['status']=='ok'}
            if len(results)>1:
                raise ValueError(f'Invariant mismatch at {name} {mode} {i+1}')
            data.append((name,i+1,rows))
    return engines, data


def elapsed(row):
    return float(row['poly_s'])


def compare(data, before, after, repeats):
    changes = collections.defaultdict(lambda: [0.,0.,0,0,0.,0.])
    for name, _, rows in data:
        common = all(row['status']=='ok' for row in rows.values())
        for index, label in enumerate((before,after)):
            changes[name][index] += elapsed(rows[label])
            changes[name][index+2] += rows[label]['status']!='ok'
            if common:
                changes[name][index+4] += elapsed(rows[label])
    # Resample whole curves. Within-curve projections share geometry and
    # a random simplification stream and must stay together in each draw.
    rng = random.Random(119035)
    samples = list(changes.values())
    def delta(draw):
        a,b,c,d,e,f = map(sum, zip(*draw))
        return 100*(b/a-1),d-c,100*(f/e-1) if e else math.nan
    estimate, unresolved, completed = delta(samples)
    intervals = [delta(rng.choices(samples,k=len(samples))) for _ in range(repeats)]
    bounds = []
    for col in zip(*intervals):
        # All-failed resamples have no defined completed-time ratio.
        values = [v for v in col if math.isfinite(v)]
        bounds.append((quantile(values,.025),quantile(values,.975)))
    both, gained, lost, different = 0, [], [], 0
    for name, i, rows in data:
        a,b = rows[before], rows[after]
        if a['status']==b['status']=='ok':
            both += 1
            different += a['gauss']!=b['gauss']
        elif (a['status']=='ok') != (b['status']=='ok'):
            (lost if a['status']=='ok' else gained).append((name,i))
    print(f'  {before} -> {after}   time {estimate:+.2f}% [{bounds[0][0]:+.2f},{bounds[0][1]:+.2f}]'
          f'   common {completed:+.2f}% [{bounds[2][0]:+.2f},{bounds[2][1]:+.2f}]'
          f'   unresolved {unresolved:+d} [{bounds[1][0]:+d},{bounds[1][1]:+d}]'
          f'   both {both}   different diagrams {different}   gained {len(gained)}   lost {len(lost)}'
          f'   faster curves {sum(b<a for a,b,*_ in samples)}/{len(samples)}')
    for outcome, ids in [('gained',gained),('lost',lost)]:
        if ids:
            print('   ',outcome,ids)


def summarize(root, group, mode, repeats):
    engines, data = cohort(root,group,mode)
    common = [rows for _,_,rows in data if all(r['status']=='ok' for r in rows.values())]
    print(group,mode,len(data),'eligible',sum(int(rows['base']['adaptive']) for _,_,rows in data),
          'common',len(common))
    for label in engines:
        rows = [rows[label] for _,_,rows in data]
        status = collections.Counter(r['status'] for r in rows)
        times = [elapsed(rows[label])*1000 for rows in common]
        print(f'  {label}   {dict(status)}   total {sum(map(elapsed,rows)):.5f} s'
              f'   common {sum(times)/1000:.5f} s   common ms (median/p95/p99/max)',
              *(round(quantile(times,q),5) for q in (.50,.95,.99,1)))
    for before,after in itertools.combinations(engines,2):
        compare(data,before,after,repeats)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    parser.add_argument('--modes',nargs='+',default=['planar','sphere','rays','dbc'])
    parser.add_argument('--groups',nargs='+',default=['broad','stress'])
    parser.add_argument('--repeats',type=int,default=10000)
    args=parser.parse_args()
    for group,mode in itertools.product(args.groups,args.modes):
        summarize(args.root,group,mode,args.repeats)
