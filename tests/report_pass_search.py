#!/usr/bin/env python3
"""Render protected-search and decorated-frontier benchmarks with failures retained."""
import argparse,json
from pathlib import Path
from report_native_optimizations import elapsed,milliseconds
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('measurements',type=Path)
parser.add_argument('output',type=Path)
args=parser.parse_args();data=json.loads(args.measurements.read_text())
text=['# Protected searches and decorated frontier evaluation','',
    f"Frozen baseline: `{data['baseline_commit']}`. Full build settings, hashes and samples are in `{args.measurements.parent.name}/benchmarks.json`.",'',
    'Knotoids are the primary workload. Closed knots are included only as polynomial regression and closure-compatibility controls. No box-knot inputs are used.','',
    '## Changes and compatibility','',
    'The BFS loop relies on the existing component touch/root operation to record dependencies for traversable opposite faces. The current face is already watched. Blocked edges still explicitly watch the opposite face. This removes redundant dependency checks without changing expansion order, route tie-breaking, watched dependencies, endpoint exclusions or the planar exterior.','',
    'Subscription lists record the invalidation epoch at which their contents were validated. A prune with no intervening valid-to-invalid cache transition is provably a no-op and skips scanning. An invalidation conservatively makes all older validations stale. Actual pruning still uses the original predicate, FIFO compaction, thresholds and logical subscription counts, so the memory budget and exhaustive fallback remain unchanged. No eager removal or reverse subscription index changes the schedule.','',
    'The decorated frontier uses reusable, contiguous two-edge vertex storage and scratch buffers. Exposed-node mapping, fixed-connection parity and smoothing cusp words are computed once per crossing. Edge insertion and traversal order, cusp reduction, annular parity, exact coefficients, state/coefficient budgets and timeout checks remain. This optimization also benefits decorated evaluation without pass moves.','',
    'Frontier selection is unchanged: same baseline/early/late alternatives, RNG restoration, and strict improvement in both structural scores; DBC still scores the actual lift. The test timing driver adds sphere-arrow and plane-arrow. The baseline driver is linked against frozen production sources, with source equality checked before reusing unchanged objects; see baseline_driver.json.','',
    '## Raw knotoid simplification','',data['policy'],'',
    'Times below are milliseconds. The 121305-crossing rows are single samples, not medians. These largest stress cases measure simplification only, not their full polynomials.','',
    '| Input | Mode | Crossings | Before | After | Speedup |','|---|---|---:|---:|---:|---:|']
for r in data['simplification']:
    a,b=[elapsed(r[v]) for v in ('before','after')]
    text.append(f"| {Path(r['input']).stem} | {r['family']} | {r['initial']:,} | {milliseconds(a)} | {milliseconds(b)} | {a/b:.2f}× |")
text += ['',f"Serialized outputs match in {sum(r['identical_diagram'] for r in data['simplification'])}/{len(data['simplification'])} raw groups.",'',
    '## Polynomial and pipeline timings','',
    '`sphere` is spherical Jones; `plane` is planar loop bracket. `sphere-arrow` and `plane-arrow` exercise spherical arrow and planar loop-arrow evaluation. `dbc` is the annular invariant of the double branched cover. `knot` is the closed compatibility control. Every row uses frontier evaluation.','',
    'Mean milliseconds over three repetitions. No-pass before/after uses the respective evaluator implementation; pass before/after also includes protected simplification and unchanged selection. Failed/partial workers are shown by status. `mixed` means not every repetition completed; successful repetitions are still invariant-checked.','',
    '| Input | Profile | Mode | No-pass polynomial before | No-pass polynomial after | Pass polynomial before | Pass polynomial after | Pass total before | Pass total after |',
    '|---|---|---|---:|---:|---:|---:|---:|---:|']
def metric(r,v,k): return milliseconds(r[v].get(k)) if r[v]['status']=='ok' else r[v]['status']
for r in data['polynomial']:
    cells=[metric(r,v,'polynomial_seconds') for v in ('without_passes','after_without_passes','before','after')]
    cells += [metric(r,v,'pipeline_seconds') for v in ('before','after')]
    text.append(f"| {Path(r['input']).stem} | {r['profile']} | {r['family']} | "+' | '.join(cells)+' |')
complete=sum(all(r[v]['status']=='ok' for v in ('before','after')) for r in data['polynomial'])
text += ['',f"Native pass selections/scores match in {sum(r['same_selection'] for r in data['polynomial'])}/{len(data['polynomial'])} groups. Both pass variants completed all repetitions in {complete} groups; other statuses remain explicit. All available completed polynomials agree across all four variants."]
for filename,title in [('repeated_controls.json','Alternating repeat controls'),('knot_repeat.json','Extended closed-knot regression control')]:
    p=args.measurements.parent/filename
    if p.exists():
        d=json.loads(p.read_text());text += ['',f'## {title}','',d['policy'],'',
            '| Input / mode / profile | Metric | Before ms | After ms | Speedup |','|---|---|---:|---:|---:|']
        for r in d['results']:
            for k,v in r['medians'].items():text.append(f"| {r['input']} / {r['family']} / {r['profile'] or 'raw'} | {k} | {milliseconds(v['before'])} | {milliseconds(v['after'])} | {v['before']/v['after']:.2f}× |")
text += ['', '## Interpretation', '',
    'The alternating medium-sized raw knotoid controls improved about 3–5%. The two 121305-crossing single samples improved 1.13× (spherical) and 1.05× (planar). Small raw cases were mixed in the first sweep; this is not a claim of universal simplification speedup.', '',
    'The repeated decorated-evaluation controls improved 2.10× for the default planar case, 2.41× for isolated spherical arrow, 2.31× for isolated planar loop-arrow, 1.59× for default DBC and 2.14× for isolated DBC. Corresponding complete pipeline speedups were 1.85×, 2.37×, 2.27×, 1.40× and 2.05×. Classical spherical Jones and closed Jones use the separate evaluator, so they do not receive this allocation optimization.', '',
    'The six-block closed control initially showed about 3% slower evaluation. A dedicated 12-block, ten-repetition check gave 17.051 -> 17.077 ms for polynomial evaluation and 34.324 -> 34.234 ms for the full pipeline. The initial slowdown did not persist at that magnitude; both selected diagrams and evaluator workload remain identical. Both sets of measurements are retained.', '']
text += ['','## Validation','']
text += ['- '+c for c in json.loads((args.measurements.parent/'validation.json').read_text())['checks']]
text += ['','## Reproduction','',
    'Use matching Release compiler, SDK and Boost settings. Save the baseline executables and src tree before editing. To add arrow timing to an older baseline driver, rebuild the affected baseline objects with the helper below; it refuses to reuse objects if other production headers/sources differ.','',
    '```sh',
    'python3 tests/build_pass_runtime_baseline.py BASELINE_BUILD build-pass-local',
    f'python3 tests/benchmark_pass_search.py BASELINE_BUILD build-pass-local {args.measurements}',
    'ctest --test-dir build-pass-local --output-on-failure',
    'build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv',
    'python3 tests/repeat_pass_search.py BASELINE_BUILD build-pass-local repeated_controls.json',
    'python3 tests/repeat_pass_search.py BASELINE_BUILD build-pass-local knot_repeat.json --case curve-60-0:knot:default --blocks 12 --polynomial-repeats 10',
    'python3 tests/verify_frontier_work.py BASELINE_BUILD build-pass-local benchmarks.json frontier_work.json',
    f'python3 tests/report_pass_search.py {args.measurements} {args.output}',
    '```','',
    'Timing changes are specific to these fixtures. Structural scores are heuristics, not general runtime guarantees. The endpoint and planar protections, annular markers and resource limits were not relaxed.']
args.output.write_text('\n'.join(text)+'\n')
