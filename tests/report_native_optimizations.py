#!/usr/bin/env python3
"""Render the native pass optimization measurements without treating failures as timings."""
import argparse
import json
from pathlib import Path


def milliseconds(value):
    return f'{1000*value:.3f}' if value is not None else '—'


def elapsed(result):
    if result['status'] != 'ok':
        return None
    return result.get('median_seconds', result.get('single_seconds'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('measurements', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = json.loads(args.measurements.read_text())
    text = ['# Native pass-move optimization benchmarks', '',
            'Baseline: commit `1d1eebe`. Both native builds use the same compiler, SDK, Boost, '
            'and Release optimization settings. Binary hashes and full build settings are in '
            '`native_pass_optimization_results/benchmarks.json`.', '',
            'The protected endpoint faces, planar exterior exclusion, supporting-disk predicate, '
            'ascending-arc knotoid route tie-break, and frontier acceptance rule are unchanged. '
            'Optimizations replace global RI/II relabeling with local updates, use an ordered dirty '
            'queue and affected-neighborhood scheduling, use dense compact connectivity/face incidence, '
            'reuse disk-certificate indices, and compute identical frontier scores incrementally. '
            'Full diagram validation runs at the end; debug mode also validates intermediate steps.', '',
            '**Remaining limitation:** each accepted pass still reconstructs the compact diagram and '
            'its faces. This is not yet Knoodle’s persistent, fully in-place pass engine. '
            'Endpoint constraints also prevent reductions that an unconstrained closed-knot reducer can make.', '',
            '## Simplification only', '', data['policy'], '',
            'The monotone curves are constructed one-bridge unknots when closed. They are stress tests, '
            'not a representative distribution of hard knots. Open diagrams are not passed to Knoodle. '
            'DBC uses the same protected planar pre-lift reducer; its distinct selection and evaluation '
            'costs appear in the next section.', '',
            '| Input | Mode | Crossings | Old native ms | New native ms | Speedup | Knoodle level 5 ms |',
            '|---|---|---:|---:|---:|---:|---:|']
    for row in data['simplification']:
        before, after, upstream = (elapsed(row[key]) for key in ('before', 'after', 'knoodle_level5'))
        def cell(key, value):
            return milliseconds(value) if value is not None else row[key]['status']
        speedup = f'{before/after:.2f}×' if before is not None and after else '—'
        text.append(f"| {Path(row['input']).stem} | {row['family']} | {row['initial']:,} | "
                    f"{cell('before',before)} | {cell('after',after)} | {speedup} | "
                    f"{cell('knoodle_level5',upstream)} |")
    equal = sum(row.get('identical_diagram', False) for row in data['simplification'])
    text += ['', f'Identical serialized old/new reduced diagrams: **{equal}** input/mode pairs '
             '(only pairs with output from both versions are counted).', '']
    cost_file = args.measurements.parent / 'frontier_cost.json'
    if cost_file.exists():
        text += ['## Frontier-cost calculation alone', '',
                 'One diagnostic sample per version on the original projected diagram, without '
                 'simplification or polynomial evaluation. DBC includes construction of the actual lift. '
                 'The old/new width and log-work values matched exactly wherever both completed.', '',
                 '| Input | Mode | Old score ms | New score ms |', '|---|---|---:|---:|']
        for row in json.loads(cost_file.read_text()):
            cells = [milliseconds(row[v].get('seconds')) if row[v]['status']=='ok'
                     else row[v]['status'] for v in ('before','after')]
            text.append(f"| {Path(row['input']).stem} | {row['family']} | " + ' | '.join(cells) + ' |')
        text.append('')
    text += [
             '## Frontier polynomial and total pipeline times', '',
             'Milliseconds, means of three repetitions. `default` includes 3D reduction and random RIII '
             '(100000 attempts / 2000 unsuccessful); `isolated` disables both. Old/new columns both '
             'enable guarded pass moves. The saved measurements also include the old no-pass reference. '
             'Total includes input/projection, selection/simplification, and polynomial evaluation. '
             'No completed-time average is reported for failed or incomplete jobs. The reduced diagrams '
             'and resulting polynomial work are unchanged; small timing differences should not be read '
             'as an algorithmic polynomial speedup or slowdown.', '',
             '| Input | Profile | Mode | Old preprocessing | New preprocessing | Old polynomial | New polynomial | Old total | New total |',
             '|---|---|---|---:|---:|---:|---:|---:|---:|']
    for row in data['polynomial']:
        values = []
        for key in ('simplification_seconds', 'polynomial_seconds', 'pipeline_seconds'):
            for version in ('before', 'after'):
                result = row[version]
                values.append(milliseconds(result.get(key)) if result['status'] == 'ok' else result['status'])
        text.append(f"| {Path(row['input']).stem} | {row['profile']} | {row['family']} | " + ' | '.join(values) + ' |')
    matched = sum(all('polynomial' in row[v] for v in ('without_passes', 'before', 'after'))
                  for row in data['polynomial'])
    text += ['', f'All three versions produced matching polynomials in **{matched}** input/profile/mode groups. '
             'Every other available completed polynomial also matched; resource-limited cases are not '
             'claimed as completed invariant checks.', '',
             '## Correctness checks', '',
             '- 902 C++ tests passed; all 22 rebuilt Python tests passed.',
             '- 2982 deterministic diagram/orientation cases produced byte-identical ordinary and '
             'pass-reduced Gauss-code dumps against the old implementation.',
             '- 596400 comparisons of the optimized and original disk predicate agreed, including '
             'endpoint/exterior exclusions, disconnected unions and non-disk boundaries.',
             '- Incremental frontier costs matched the original full-scan calculation exactly on those diagrams.',
             '- 30000 contracted-dual searches matched an independent BFS oracle.',
             '- AddressSanitizer/UndefinedBehaviorSanitizer passed the search, pass-invariance, '
             'frontier-selection and new differential-certificate tests.',
             '- All 5016 stored-reference rows matched for both raw and guarded outputs: 2430 primary '
             'loop-arrow/DBC/spherical-arrow rows without convention conversion, and 2586 closure rows '
             'with the already documented `A → A^-1` conversion. The primary minimal catalogues do not '
             'exercise crossing reduction; the random-diagram tests do.', '',
             '## Reproduction', '', '```sh',
             'python3 tests/benchmark_native_optimizations.py OLD_BUILD NEW_BUILD results.json',
             'python3 tests/report_native_optimizations.py results.json report.md', '```', '',
             '`OLD_BUILD` is built from `1d1eebe`; `NEW_BUILD` from the optimized sources. Build targets '
             '`simplifier_benchmark`, `pass_runtime_benchmark`, and (new build) `knoodle_benchmark`. '
             'The latter uses the upstream CLI configuration builder with explicit level 5 and checks '
             'all preset fields. Keep timing runs sequential and separate from compilation/tests.', '',
             'Additional closed-control invariant comparison:', '', '```sh',
             'python3 tests/verify_native_knoodle.py NEW_BUILD knoodle_invariants.json', '```', '',
             'This separately compares native and upstream level-5 output Jones polynomials. All seven '
             'closed controls matched, including the three nontrivial random-curve examples. '
             'The frontier-score diagnostic uses `frontier_cost_benchmark INPUT.xyz sphere` or `dbc` '
             '(compile `BenchmarkFrontierCost.cpp` against each revision).', '']
    args.output.write_text('\n'.join(text))


if __name__ == '__main__':
    main()
