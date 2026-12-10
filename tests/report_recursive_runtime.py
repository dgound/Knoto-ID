#!/usr/bin/env python3
"""Render matched recursive-simplification versus frontier results."""
import json
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

ROOT=Path(__file__).resolve().parent
LABELS=dict(knot='Knot',sphere='Spherical knotoid',plane='Planar knotoid',dbc='DBC')
METHODS=['frontier','recursive-simplify']
def read(name):return json.loads((ROOT/name).read_text())
def ms(v,key='polynomial_seconds'):
    return f"{1000*v['median'][key]:.3f}" if v['status']=='ok' else v['status'].replace('_',' ')
def main():
    sources=[read('recursive_runtime_default.json'),read('recursive_runtime_isolated.json')]
    rows=sum([d['results'] for d in sources],[])
    assert len(rows)==88 and all(len(r['variants'])==2 and all('status' in v for v in r['variants'].values()) for r in rows)
    cli=read('recursive_runtime_cli.json')['results']
    cli={(r['case'],r['family'],r['passes'],r['profile']):r for r in cli}
    diagnostics=read('recursive_runtime_diagnostics.json')
    pairs=sum(all(r['variants'][m]['status']=='ok' for m in METHODS) for r in rows)
    compared=sum(r.get('polynomial_match') is True for r in rows)
    new_only=sum(r['variants']['frontier']['status']!='ok' and r['variants']['recursive-simplify']['status']=='ok' for r in rows)
    frontier_only=sum(r['variants']['frontier']['status']=='ok' and r['variants']['recursive-simplify']['status']!='ok' for r in rows)
    wins=sum(r.get('recursive_speedup',{}).get('polynomial_seconds',0)>1 for r in rows)
    # Confirm the unchanged frontier values against the previous experiment.
    old={}
    for name in ['pass_runtime_selected_default.json','pass_runtime_selected_frontier.json']:
        for r in read(name)['results']:
            for passes in [False,True]:
                v=r['variants']['passes' if passes else 'baseline']['warmup']
                if 'polynomial_sha256' in v:old[(r['case'],r['family'],passes,r['profile'])]=v['polynomial_sha256']
    for r in rows:
        hashes={s['polynomial_sha256'] for v in r['variants'].values() for s in [v['warmup']]+v['samples'] if 'polynomial_sha256' in s}
        previous=old.get((r['case'],r['family'],r['passes'],r['profile']))
        if previous:hashes.add(previous)
        assert len(hashes)<=1,(r['case'],r['family'],r['passes'])
    lines=['# Simplifying recursion versus frontier', '',
           'Measured 2026-12-09 on macOS arm64, Release C++14 (`-O3 -DNDEBUG`).', '',
           f'**{len(rows)} matched method pairs:** {pairs} completed all measured batches on both sides; '
           f'{compared} pairs produced comparable polynomials, all identical. '
           f'Recursion alone completed {new_only} pairs; frontier alone completed {frontier_only}. '
           f'Recursion was faster in {wins}/{pairs} jointly completed polynomial timings.', '',
           ('Under these limits, simplifying recursion did not complete any case that frontier failed. '
            'The results favor retaining frontier for these high-crossing chains. '
            'Small ratios near 1, especially for sub-millisecond evaluations, should not be read as meaningful speed differences.'
            if new_only==0 else 'Completion tradeoffs depend on the input; see the per-family counts and full table.'), '',
           '## What was tested', '',
           'New opt-in `--polynomial-method=recursive-simplify`: exact coefficient arithmetic and '
           'Reidemeister I/II simplification at every smoothing node, with the existing region-based crossing order. '
           'Ordinary Knoto-ID recursion already had these reductions; this experiment extends that machinery '
           'to annular DBC and gives it an explicit exact-arithmetic mode. The default methods are unchanged.', '',
           'The scope is **local RI/II reductions during recursion**. Pass moves remain optional preprocessing. '
           'This is not the full Knoodle experimental Jones implementation: no branch pass rerouting, ReAPR, '
           'connected-sum factorization, or new memoization is included. Both compared evaluators are exact, '
           'but their coefficient storage, crossing order, and reuse of intermediate results differ. '
           'These timings compare the implementations, not just one abstract algorithmic feature.', '',
           'For spherical knotoids, endpoint regions are protected; planar mode also protects the exterior. '
           'DBC uses the actual lifted diagram and protects both marked annular regions. Smoothing may produce '
           'multiple components: the distance between marked faces counts essential circles and their `v` powers. '
           'The `delta` exponent uses the reduced normalization only when no essential circles remain. '
           'Every candidate RI/II region must have a single boundary, excluding reductions across holes.', '',
           '## Normal preprocessing, pass preprocessing off', '',
           'Milliseconds; recursion speedup is frontier/recursion. Values below 1 favor frontier. '
           'A timeout/resource failure is not a successful runtime measurement. DBC crossing counts are those of the planar knotoid before lifting.', '',
           '| Chain | Mode | Final crossings | Frontier polynomial | Recursive polynomial | Recursion speedup | Frontier pipeline | Recursive pipeline | CLI frontier → recursion |',
           '| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |']
    for r in rows:
        if r['profile']!='default' or r['passes'] or r['case'] not in ['curve-32-1','curve-32-2','curve-60-0']:continue
        f,t=[r['variants'][m] for m in METHODS]
        speed=f"{r['recursive_speedup']['polynomial_seconds']:.3f}×" if 'recursive_speedup' in r else '—'
        c=cli.get((r['case'],r['family'],False,r['profile']))
        wall=' → '.join(f"{1000*c['variants'][m]['median_seconds']:.3f}" if 'median_seconds' in c['variants'][m] else c['variants'][m]['status'].replace('_',' ') for m in METHODS) if c else '—'
        lines.append(f"| {r['case']} | {LABELS[r['family']]} | {f['warmup']['final']} | {ms(f)} | {ms(t)} | {speed} | {ms(f,'pipeline_seconds')} | {ms(t,'pipeline_seconds')} | {wall} |")
    lines+=['', '![Polynomial comparison on high-crossing chains](recursive_runtime_default.png)', '',
            '## Completion counts', '', '| Profile | Pass preprocessing | Mode | Frontier | Recursion |', '| --- | --- | --- | ---: | ---: |']
    for profile in ['default','isolated']:
        for passes in [False,True]:
            for family in LABELS:
                group=[r for r in rows if (r['profile'],r['passes'],r['family'])==(profile,passes,family)]
                n=[sum(r['variants'][m]['status']=='ok' for r in group) for m in METHODS]
                lines.append(f"| {profile} | {'on' if passes else 'off'} | {LABELS[family]} | {n[0]}/{len(group)} | {n[1]}/{len(group)} |")
    lines+=['', '## Evidence of simplification below the root', '',
            'Separate diagnostic executions, normal preprocessing and pass preprocessing off. Counts accumulate '
            'over visited branches, not distinct moves in the original diagram. Timeout rows are partial counts.', '',
            '| Chain | Mode | Outcome | Nodes | Leaves | Interior RI | Interior RII |',
            '| --- | --- | --- | ---: | ---: | ---: | ---: |']
    for r in diagnostics:
        outcome='timeout (partial)' if 'Timeout' in r['outcome'] else r['outcome']
        lines.append(f"| {r['case']} | {LABELS[r['family']]} | {outcome} | {r['nodes']:,} | {r['leaves']:,} | {r['interior_type_I']:,} | {r['interior_type_II']:,} |")
    lines+=['', '## Protocol and limits', '',
            '- Nine deterministic chains (24, 32, or 60 vertices), including the six high-crossing chains '
            'from the previous study. Raw open projections of those six have 85–454 crossings. '
            'One projection `(0.23,0.47,1)`, RNG seed 1. This is a synthetic regression suite, not a representative distribution of all knots/knotoids.',
            '- The normal profile includes 3D reduction, RI/II, and random RIII (100,000 attempts; 2,000 unsuccessful). '
            'The isolated profile disables 3D reduction and RIII and covers `curve-32-1` and `curve-32-2`. '
            'Both profiles run with pass preprocessing off and on. The on setting uses the frontier-aware selector '
            'from the previous task, unchanged for both evaluators; it is not optimized for recursive evaluation.',
            '- Each method receives the same preprocessed diagram by construction: only the evaluation method '
            'changes after the fresh seeded preprocessing. Final crossing counts are checked across every repeat.',
            '- One warmup and three alternating measured batches for successful variants. Target batch duration '
            '100 ms, at most 200 fresh pipeline repeats. Tables show medians of per-evaluation batch means. '
            'Failed warmups are not repeatedly timed. `unstable` means a warmup completed but a measured batch failed.',
            '- Nominal evaluation timeout 5 s, using the existing one-second clock granularity (actual cutoff can '
            'be between about 4 and 5 s); external worker limit 10 s. Frontier limits remain 65,536 states and '
            '4,194,304 coefficients. Recursion uses depth-first evaluation without those frontier-specific limits.',
            '- Polynomial timing includes engine construction; DBC includes lifting and its annular evaluator. '
            'Pipeline timing includes projection and preprocessing. Whole-command checks include startup and output. '
            'Builds and correctness tests finished before sequential timing began.',
            '- All completed values were checked across methods, repetitions, CLI calls, and available prior '
            'frontier results. No arrow-polynomial timings were collected, although correctness tests cover those variants.', '',
            '## Validation', '',
            '900 CTest tests passed. The enhanced engine suite compares the new exact mode against existing '
            'recursive, exhaustive, and frontier engines. DBC matches 21 stored independent reference polynomials. '
            'The new annular test covers 2,420 ordered marked-face pairs, including coincident markers, and exercises '
            '2,092 interior RI and 404 interior RII reductions. These suites also passed AddressSanitizer and '
            'UndefinedBehaviorSanitizer; the slow sanitizer-only enhanced-suite run used `KNOTOID_TEST_TIMEOUT=60` '
            'after the normal 10-second test budget proved insufficient. Production/benchmark limits were unchanged. '
            'The rebuilt Python extension passed mode selection, engine reuse, statistics, DBC, and crossing-free-core checks.', '',
            '## Reproduce', '', '```sh',
            'cmake --build build-speed --target pass_runtime_benchmark polynomial_invariant -j4',
            'python3 tests/benchmark_recursive_runtime.py build-speed/tests/pass_runtime_benchmark tests/recursive_runtime_default.json',
            'python3 tests/benchmark_recursive_runtime.py build-speed/tests/pass_runtime_benchmark tests/recursive_runtime_isolated.json --profile isolated --cases curve-32-1 curve-32-2',
            'python3 tests/benchmark_recursive_cli.py build-speed/src/polynomial_invariant tests/recursive_runtime_default.json tests/recursive_runtime_cli.json',
            'python3 tests/diagnose_recursive_runtime.py build-speed/tests/pass_runtime_benchmark tests/recursive_runtime_diagnostics.json',
            'python3 tests/report_recursive_runtime.py', '```', '',
            'The JSON files retain input/binary hashes, full successful polynomials, samples, failure details, and commands.', '',
            '## All matched pairs', '',
            '| Profile | Passes | Chain | Mode | Crossings | Frontier polynomial (ms) | Recursion polynomial (ms) | Recursion speedup |',
            '| --- | --- | --- | --- | ---: | ---: | ---: | ---: |']
    for r in rows:
        f,t=[r['variants'][m] for m in METHODS]
        speed=f"{r['recursive_speedup']['polynomial_seconds']:.3f}×" if 'recursive_speedup' in r else '—'
        lines.append(f"| {r['profile']} | {'on' if r['passes'] else 'off'} | {r['case']} | {LABELS[r['family']]} | {f['warmup']['final']} | {ms(f)} | {ms(t)} | {speed} |")
    (ROOT/'RECURSIVE_SIMPLIFY_RUNTIME.md').write_text('\n'.join(lines)+'\n')
    fig,axes=plt.subplots(1,3,figsize=(13,5.6),sharey=True)
    cases=[f'curve-{size}-{i}' for size in [32,60] for i in range(3)]
    for ax,family in zip(axes,['sphere','plane','dbc']):
        group={r['case']:r for r in rows if r['profile']=='default' and not r['passes'] and r['family']==family}
        for y,name in enumerate(cases):
            for method,offset,color in [('frontier',-.14,'#2166ac'),('recursive-simplify',.14,'#b35806')]:
                v=group[name]['variants'][method]
                if v['status']=='ok':
                    ax.scatter(v['median']['polynomial_seconds']*1000,y+offset,c=color,s=40,
                               label=('Frontier' if method=='frontier' else 'Simplifying recursion') if y==0 else None)
                else:
                    label={'resource_limit':'resource limit','timeout':'time limit','unstable':'unstable'}.get(v['status'],v['status'])
                    ax.text(.97,y+offset,label,transform=ax.get_yaxis_transform(),color=color,ha='right',va='center',fontsize=8)
        ax.set_xscale('log');ax.set_xlim(.02,500000);ax.set_ylim(5.6,-.6)
        ax.axvline(5000,color='#aaaaaa',linestyle=':',linewidth=.8)
        ax.text(5000,-.43,'5 s budget',ha='center',fontsize=8,color='#666666')
        ax.set_title(LABELS[family]);ax.set_xlabel('Polynomial evaluation (ms; log scale)')
        ax.set_yticks(range(6));ax.set_yticklabels(cases);ax.grid(axis='x',alpha=.17)
    axes[0].legend(loc='upper left',bbox_to_anchor=(0,-.17),ncol=2,frameon=False)
    fig.suptitle('Simplifying recursion vs frontier · pass preprocessing off',fontsize=15)
    fig.text(.5,.015,'Normal preprocessing · identical inputs and seed · failed evaluations shown as labels, not timings',ha='center',fontsize=10)
    fig.tight_layout(rect=(0,.08,1,.94))
    fig.savefig(ROOT/'recursive_runtime_default.png',dpi=170);fig.savefig(ROOT/'recursive_runtime_default.svg')
    print(f'{len(rows)} pairs; {pairs} both complete; {compared} comparable polynomials; {new_only} recursion-only / {frontier_only} frontier-only; {wins} recursion wins')
if __name__=='__main__':main()
