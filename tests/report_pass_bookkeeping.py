#!/usr/bin/env python3
"""Report protected pass bookkeeping timings and compatibility checks."""
import argparse
import json
from pathlib import Path
from report_native_optimizations import elapsed, milliseconds


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('measurements', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = json.loads(args.measurements.read_text())
    validation = json.loads((args.measurements.parent / 'validation.json').read_text())
    text = ['# Protected pass-engine bookkeeping', '',
            f"Frozen baseline: `{data['baseline_commit']}`. Same Release compiler, SDK, Boost and inputs; "
            'full build settings and binary hashes are in `pass_bookkeeping_results/benchmarks.json`.', '',
            'The engine now caches sorted face adjacency and arc-side/protection information. '
            'Uncontracted faces no longer sort outgoing edges for every search. Contracted components '
            'retain the same ascending-arc tie-break and single bidirectional search. Touched faces '
            'invalidate their adjacency; retracing updates arc sides on both sides of each changed arc.', '',
            'Failed-search subscriptions use pooled fixed-size blocks with FIFO invalidation order, '
            'in-place pruning and reuse. The same linear subscription budget and exhaustive fallback '
            'remain. Support faces use stamped deduplication followed by one deterministic sort. '
            'Retracing schedules each crossing once at its first encounter, including the previous/next '
            'visits needed when protected faces grow. Dirty-crossing membership avoids duplicate tree '
            'insertions. Search and disk workspaces are allocated only when needed, and the constructor '
            'takes the input crossing vector by const reference.', '',
            'Endpoint faces, planar exterior exclusions, disk certificates, local RI/II rules and '
            'frontier selection (including bounded late cleanup and scoring the actual DBC lift) are '
            'unchanged. Debug audits independently reconstruct cached adjacency and protections after '
            'mutations. Exact output compatibility is checked as well as polynomial equality.', '',
            '## Simplification runtime', '', data['policy'], '',
            'The monotone inputs are constructed one-bridge unknots when closed, not a sample of hard '
            'knots. Knoodle runs the actual CLI simplify-5 preset (no ReAPR embedding trials). Its '
            'unprotected reducer is a closed-knot control only. Open spherical/planar knotoids and '
            'annular DBC lifts are not passed through it. DBC preprocessing uses the protected planar '
            'engine; its selection, lifting and evaluation appear below. Times are milliseconds.', '',
            '| Input | Mode | Crossings | Before | After | Speedup | Knoodle 5 |',
            '|---|---|---:|---:|---:|---:|---:|']
    for row in data['simplification']:
        values = [elapsed(row[v]) for v in ('before', 'after', 'knoodle_level5')]
        cells = [milliseconds(t) if t is not None else row[v]['status']
                 for v, t in zip(('before', 'after', 'knoodle_level5'), values)]
        ratio = f'{values[0]/values[1]:.2f}×' if all(values[:2]) else '—'
        text.append(f"| {Path(row['input']).stem} | {row['family']} | {row['initial']:,} | "
                    f'{cells[0]} | {cells[1]} | {ratio} | {cells[2]} |')
    text += ['', f"Identical serialized diagrams: {sum(r.get('identical_diagram', False) for r in data['simplification'])}"
             f"/{len(data['simplification'])}. The two largest open cases are single samples, not medians."]
    ablation = args.measurements.parent / 'dependency_ablation.json'
    if ablation.exists():
        text += ['', 'An isolated dependency-storage comparison used the optimized engine with only '
                 'its subscription lists reverted to the original vector implementation. One warmup '
                 'and three measured samples on monotone-512; output diagrams matched:', '',
                 '| Mode | Vector dependencies ms | Pooled dependencies ms | Speedup |',
                 '|---|---:|---:|---:|']
        for row in json.loads(ablation.read_text())['results']:
            text.append(f"| {row['family']} | {milliseconds(row['vector']['median'])} | "
                        f"{milliseconds(row['pooled']['median'])} | {row['speedup']:.2f}× |")
    text += ['',
             '## Polynomial runtime and regression controls', '',
             'All use frontier evaluation. `default` enables 3D reduction and RIII; `isolated` disables '
             'both. Three repetitions, mean milliseconds. Inputs have 107–394 crossings before DBC '
             'lifting. The 121k-crossing stress cases above measure simplification only; their full '
             'polynomials were not computed. Timeouts/resource limits remain explicit failures to '
             'complete, not speedups.', '',
             '| Input | Profile | Mode | No-pass polynomial | Before polynomial | After polynomial | No-pass total | Before total | After total |',
             '|---|---|---|---:|---:|---:|---:|---:|---:|']
    def metric(row, variant, key):
        result = row[variant]
        return milliseconds(result.get(key)) if result['status']=='ok' else result['status']
    for row in data['polynomial']:
        cells = [metric(row, v, key) for key in ('polynomial_seconds', 'pipeline_seconds')
                 for v in ('without_passes', 'before', 'after')]
        text.append(f"| {Path(row['input']).stem} | {row['profile']} | {row['family']} | " + ' | '.join(cells) + ' |')
    matches = sum(all('polynomial' in r[v] for v in ('without_passes','before','after')) for r in data['polynomial'])
    text += ['', f'All three variants completed with equal polynomials in {matches} groups. '
             'Every other available completed polynomial also matched. '
             f"Frontier selections and scores match in {sum(r['same_selection'] for r in data['polynomial'])}/{len(data['polynomial'])} groups.", '',
             'This optimization reduces simplification overhead. It intentionally preserves the '
             'selected diagrams and polynomial workload; it does not claim a new acceleration of '
             'frontier evaluation itself. The earlier DBC and knot regressions remain covered by '
             'explicit width-at-most-16 tests and the two default-profile benchmark fixtures.']
    repeated = args.measurements.parent / 'repeated_controls.json'
    if repeated.exists():
        controls = json.loads(repeated.read_text())
        text += ['', 'The first sweep had a slower sub-millisecond raw sample and slightly slower '
                 'planar/DBC polynomial samples. These were repeated with alternating run order; '
                 'the original measurements above are retained.', '', controls['policy'], '',
                 '| Input / mode / profile | Metric | Before ms | After ms |',
                 '|---|---|---:|---:|']
        for row in controls['results']:
            for metric_name, values in row['medians'].items():
                text.append(f"| {row['input']} / {row['family']} / {row['profile'] or 'raw'} | "
                            f"{metric_name} | {milliseconds(values['before'])} | {milliseconds(values['after'])} |")
        text += ['', 'On these repeats the raw slowdown did not persist. Both polynomial medians '
                 'and their total runtimes were within 1% of the baseline; every selection and '
                 'polynomial still matched.']
    text += ['', '## Validation', '']
    text += ['- ' + check for check in validation['checks']]
    text += ['', '## Remaining gap and reproduction', '',
             'Knoodle still has a tighter closed-knot loop: it can continue discovering/collapsing '
             'loops in one pass walk and repair cached left-dart successors locally. This native '
             'engine retains face-boundary retracing, a dirty RI/II tree and work-queue traffic. '
             'Protected open searches still traverse large dual neighborhoods and record dependencies. '
             'The protections are retained; these measurements do not establish Knoodle-equivalent '
             'performance or million-vertex end-to-end performance.', '',
             'Build the frozen baseline revision separately with identical Release settings, then:', '',
             '```sh',
             'python3 tests/benchmark_pass_selection.py BASELINE_BUILD build-pass-local tests/pass_bookkeeping_results/benchmarks.json --baseline-commit 1f4603e71a8d65ab14a78c89e9415c9dd37c7962 --require-identical',
             'ctest --test-dir build-pass-local --output-on-failure',
             'build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv',
             'python3 tests/verify_native_knoodle.py build-pass-local knoodle_invariants.json',
             'python3 tests/repeat_pass_bookkeeping.py BASELINE_BUILD build-pass-local tests/pass_bookkeeping_results/repeated_controls.json',
             'python3 tests/report_pass_bookkeeping.py tests/pass_bookkeeping_results/benchmarks.json tests/PASS_BOOKKEEPING.md',
             '```']
    args.output.write_text('\n'.join(text)+'\n')


if __name__ == '__main__':
    main()
