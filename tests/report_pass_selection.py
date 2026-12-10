#!/usr/bin/env python3
"""Report matched timings for the conservative frontier-selection policy."""
import json
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent
LABELS = dict(knot='Knot', sphere='Spherical knotoid', plane='Planar knotoid', dbc='DBC')

def read(name):
    return json.loads((ROOT / name).read_text())

def milliseconds(variant, key='polynomial_seconds'):
    return f"{1000 * variant['median'][key]:.3f}" if variant['status']=='ok' else variant['status'].replace('_', ' ')

def main():
    datasets = [read('pass_runtime_selected_frontier.json'), read('pass_runtime_selected_default.json')]
    rows = sum([d['results'] for d in datasets], [])
    old = sum([read(p)['results'] for p in ['pass_runtime_frontier.json', 'pass_runtime_default_preprocessing.json']], [])
    old = {(r['case'],r['family'],r['profile']):r for r in old}
    cli = read('pass_runtime_selected_cli.json')['results']
    cli = {(r['case'],r['family'],r['profile']):r for r in cli}
    # Cross-check all newly completed results against all historical completed results.
    checked = 0
    for r in rows:
        prior = old[(r['case'],r['family'],r['profile'])]
        hashes = {v['warmup']['polynomial_sha256'] for entry in (r,prior) for v in entry['variants'].values()
                  if 'polynomial_sha256' in v['warmup']}
        assert len(hashes)<=1, (r['case'],r['family'],r['profile'])
        if hashes: checked += 1
    complete = sum(r.get('polynomial_match') is True for r in rows)
    regressions = sum(r['variants']['baseline']['status']=='ok' and r['variants']['passes']['status']!='ok' for r in rows)
    accepted = sum(r['variants']['passes']['warmup']['selection']['kept_candidate'] for r in rows)
    lines = ['# Frontier-selected pass moves: runtime rerun', '',
             'Measured 2026-12-09 on macOS arm64 with the Release build (`-O3 -DNDEBUG`).', '',
             f'{len(rows)} matched configurations; {accepted} accept the pass candidate. '
             f'{complete} pairs completed on both sides and matched exactly. '
             f'{regressions} cases completed without the flag but failed with it. '
             f'All {checked} configurations with available polynomial results also agree with the earlier study.', '',
             '## Selection policy', '',
             'Run ordinary and pass-enabled preprocessing from the same diagram and RNG state. '
             'Keep the pass candidate only when **both maximum frontier width and estimated total work strictly decrease**; '
             'otherwise retain the exact baseline. Preserve the baseline RNG continuation for subsequent projections. '
             'The crossing order is shared with both frontier evaluators. DBC scores the actual lifted knot; '
             'the moves themselves still act on the planar knotoid before lifting.', '',
             'The work proxy is `sum_i i * Catalan(b_i/2)`, where `b_i` is the boundary size before the ith '
             'crossing in the deterministic greedy evaluation order. It is accumulated in log space. '
             'The factor i approximates coefficient-span growth. This is a structural heuristic, not an actual '
             'state count, memory bound, or runtime guarantee. In particular, the work proxy alone favored '
             'the earlier knotoid and DBC regressions. Requiring a strictly narrower peak deliberately rejects '
             'those equal-width cases and sacrifices some successful equal-width reductions.', '',
             '## Representative matched timings', '',
             'Milliseconds; speedup is off/on. Pipeline time includes projection, **both simplification trials**, '
             'cost estimation, and evaluation. DBC polynomial time includes construction of the selected lift.', '',
             '| Profile | Chain | Mode | Choice | Crossings off → on | Polynomial off → on (ms) | Polynomial speedup | Pipeline off → on (ms) | CLI wall off → on (ms) |',
             '| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: |']
    for r in rows:
        if not ((r['profile']=='default' and r['case'] in ['curve-32-1','curve-32-2','curve-60-0']) or
                (r['profile']=='isolated' and r['case']=='curve-32-1' and r['family']=='dbc')):
            continue
        b,p = r['variants']['baseline'],r['variants']['passes']
        decision = 'passes' if p['warmup']['selection']['kept_candidate'] else 'baseline'
        speed = f"{r['speedup']['polynomial_seconds']:.2f}×" if 'speedup' in r else '—'
        c = cli.get((r['case'],r['family'],r['profile']))
        wall = (' → '.join(f"{1000*c['variants'][v]['median_seconds']:.3f}" if 'median_seconds' in c['variants'][v]
                           else c['variants'][v]['warmup']['status'].replace('_',' ') for v in ['baseline','passes'])) if c else '—'
        lines.append(f"| {r['profile']} | {r['case']} | {LABELS[r['family']]} | {decision} | "
                     f"{b['warmup']['final']} → {p['warmup']['final']} | {milliseconds(b)} → {milliseconds(p)} | {speed} | "
                     f"{milliseconds(b,'pipeline_seconds')} → {milliseconds(p,'pipeline_seconds')} | {wall} |")
    lines += ['', '![Normal-preprocessing polynomial timings](pass_runtime_selected_default.png)', '',
              '## Completion counts', '', '| Profile | Mode | Off completes | On completes |', '| --- | --- | ---: | ---: |']
    for profile in ['isolated','default']:
        for family in LABELS:
            group = [r for r in rows if r['profile']==profile and r['family']==family]
            n = [sum(r['variants'][v]['status']=='ok' for r in group) for v in ['baseline','passes']]
            lines.append(f'| {profile} | {LABELS[family]} | {n[0]}/{len(group)} | {n[1]}/{len(group)} |')
    lines += ['', '## Interpretation and limits', '',
              '- The previous normal-preprocessing `curve-60-0` spherical and planar failures are rejected: '
              'both candidates have peak width 22, so the baseline diagram with 128 crossings is retained. '
              'The former raw pass pipeline selected 102 crossings and exceeded the coefficient budget.',
              '- The isolated DBC regression on `curve-32-1` is also rejected (lifted width 20 on both sides). '
              'The earlier unconditional pass evaluation took about 1,150 ms versus 325 ms without passes; '
              'those historical timings are retained in `PASS_MOVES_RUNTIME.md`, not treated as matched timings from this rerun.',
              '- Normal `curve-32-2` demonstrates why DBC needs its own cost: the knotoid candidate widens '
              '14 → 18 and is rejected, while the actual lifted frontier narrows 20 → 16 and is accepted.',
              '- Retaining the baseline preserves its polynomial workload, but still pays the candidate construction '
              'and scoring overhead. Even accepted candidates can make the whole pipeline slower when evaluation is cheap.',
              '- Some high-crossing cases still hit the unchanged resource/time limits. A narrower frontier is not '
              'a guarantee of completion. Failed evaluations are never counted as fast successful runs.',
              '- Nine deterministic synthetic chains and one fixed projection are a regression benchmark, not evidence '
              'of a universal speedup. Arrow polynomials were not timed. The estimate also does not predict the default recursive evaluator.', '',
              '## Method and reproducibility', '',
              'Same saved inputs, projection `(0.23, 0.47, 1)`, seed 1, exact frontier evaluator, 65,536-state '
              'and 4,194,304-coefficient limits. Nominal evaluator timeout is 5 s (existing coarse clock); '
              'the worker has a separate wall limit. One warmup plus three alternating measured batches, '
              'targeting 100 ms per batch with at most 200 fresh seeded pipelines. Reported values are medians '
              'of batch means. Jobs run sequentially after builds and tests finish. CLI checks use three whole-command '
              'wall times after warmup. See JSON files for binary/input hashes, samples, decisions, and failure details.', '',
              'Validation: all 899 CTest tests passed; the raw pass-invariance and new frontier-selection tests '
              'also passed with AddressSanitizer and UndefinedBehaviorSanitizer. New checks cover exact baseline '
              'retention, RNG continuation, peak-width agreement with the evaluator, DBC lifting, and polynomial equality.', '',
              '```sh',
              'cmake --build build-speed --target pass_runtime_benchmark polynomial_invariant -j4',
              'python3 tests/benchmark_pass_runtime.py build-speed/tests/pass_runtime_benchmark tests/pass_runtime_selected_frontier.json --profiles isolated',
              'python3 tests/benchmark_pass_runtime.py build-speed/tests/pass_runtime_benchmark tests/pass_runtime_selected_default.json --profiles default',
              'python3 tests/benchmark_pass_cli_runtime.py build-speed/src/polynomial_invariant tests/pass_runtime_selected_default.json tests/pass_runtime_selected_cli.json',
              'python3 tests/report_pass_selection.py', '```', '',
              '## All matched configurations', '',
              '| Profile | Chain | Mode | Candidate width | Choice | Polynomial off → on (ms) | Pipeline off → on (ms) |',
              '| --- | --- | --- | ---: | --- | ---: | ---: |']
    for r in rows:
        b,p=r['variants']['baseline'],r['variants']['passes'];c=p['warmup']['selection']
        lines.append(f"| {r['profile']} | {r['case']} | {LABELS[r['family']]} | "
                     f"{c['baseline_width']} → {c['candidate_width']} | {'passes' if c['kept_candidate'] else 'baseline'} | "
                     f"{milliseconds(b)} → {milliseconds(p)} | {milliseconds(b,'pipeline_seconds')} → {milliseconds(p,'pipeline_seconds')} |")
    (ROOT/'PASS_MOVES_FRONTIER_SELECTION.md').write_text('\n'.join(lines)+'\n')

    fig, axes=plt.subplots(1,3,figsize=(13,5.4),sharey=True)
    cases=[f'curve-{size}-{i}' for size in [32,60] for i in range(3)]
    for ax,family in zip(axes,['sphere','plane','dbc']):
        group={r['case']:r for r in rows if r['profile']=='default' and r['family']==family}
        for y,case in enumerate(cases):
            r=group[case]
            for label,offset,color in [('baseline',-.13,'#555555'),('passes',.13,'#6f42c1')]:
                v=r['variants'][label]
                if v['status']=='ok':
                    ax.scatter(1000*v['median']['polynomial_seconds'],y+offset,c=color,s=42,
                               label=('Flag off' if label=='baseline' else 'Flag on, selected') if y==0 else None)
                else:
                    ax.text(5300,y+offset,'limit',color=color,va='center',fontsize=9)
            if not r['variants']['passes']['warmup']['selection']['kept_candidate']:
                ax.text(.96,y+.36,'baseline kept',transform=ax.get_yaxis_transform(),ha='right',va='center',fontsize=8,color='#6f42c1')
        ax.set_xscale('log');ax.set_xlim(.1,18000);ax.set_title(LABELS[family]);ax.grid(axis='x',alpha=.18)
        ax.set_xlabel('Polynomial evaluation (ms; log scale)')
        ax.set_yticks(range(6));ax.set_yticklabels(cases)
        ax.set_ylim(5.6,-.6)
    axes[0].legend(loc='upper left',bbox_to_anchor=(0,-.17),frameon=False,ncol=2)
    fig.suptitle('Frontier-selected pass moves · normal preprocessing',fontsize=15)
    fig.text(.5,.015,'Same inputs and seed · medians of three batches · limits shown separately from successful times',ha='center',fontsize=10)
    fig.tight_layout(rect=(0,.08,1,.94))
    fig.savefig(ROOT/'pass_runtime_selected_default.png',dpi=170)
    fig.savefig(ROOT/'pass_runtime_selected_default.svg')
    print(f'{len(rows)} pairs, {complete} matching completed pairs, {regressions} completion regressions')

if __name__=='__main__': main()
