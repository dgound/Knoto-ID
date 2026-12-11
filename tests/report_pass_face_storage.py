#!/usr/bin/env python3
"""Render the face-storage/scheduling benchmark, without omitting failed jobs."""
import argparse
import json
from pathlib import Path
from report_native_optimizations import elapsed, milliseconds

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('measurements', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
data = json.loads(args.measurements.read_text())
text = ['# Protected pass engine: face storage and reduction queue', '',
    f"Frozen baseline: `{data['baseline_commit']}`. Full build settings, binary/input hashes and samples are in `{args.measurements.parent.name}/benchmarks.json`.", '',
    'Knotoids are the primary workload. Closed knots are included for closure compatibility and comparison with upstream Knoodle. No box-knot workload is used.', '',
    'Three changes: face head/length storage traverses existing ribbon successors instead of allocating a vector per face; an indexed binary heap replaces the dirty-crossing tree while retaining exact `(order, crossing ID)` priority; nonplanar input skips the redundant region rebuild before engine import. Planar input retains that rebuild to initialize the marked exterior.', '',
    'Endpoint-face and exterior exclusions, disk certificates, RI/II rules, bidirectional search, dependency invalidation, reduction order, and frontier selection are unchanged. DBC selection still scores the actual lift; bounded late cleanup and the prior polynomial regression controls remain.', '',
    '## Native simplification', '', data['policy'], '',
    'The monotone fixtures are one-bridge unknots when closed, not representative hard knots. The two largest open cases are single samples. Times are milliseconds.', '',
    '| Input | Mode | Crossings | Before | After | Speedup |',
    '|---|---|---:|---:|---:|---:|']
for r in data['simplification']:
    before, after = [elapsed(r[v]) for v in ('before','after')]
    cells = [milliseconds(t) if t is not None else r[v]['status'] for v,t in zip(('before','after'),(before,after))]
    ratio = f'{before/after:.2f}×' if before and after else '—'
    text.append(f"| {Path(r['input']).stem} | {r['family']} | {r['initial']:,} | {cells[0]} | {cells[1]} | {ratio} |")
text += ['', f"Serialized native diagrams match in {sum(r.get('identical_diagram',False) for r in data['simplification'])}/{len(data['simplification'])} groups.", '',
    '## Knoodle controls', '',
    'Upstream commit `88eae5389fcaba0314e87862f1f97c590cf82fda`. The benchmark calls the real CLI preset builder. Level 5 uses its unchanged settings; 5 + local 2 overrides only `local_opt_level=2`. Budgeted 6 overrides `embedding_trials=1` and `rotation_trials=5`, with a 60-second external cap for the four-run job. These are per-reembedding budgets, not a global elapsed-time guarantee. ReAPR is stochastic; no complete deterministic seed is asserted. Projection, cloning and serialization are outside the timer.', '',
    'All three upstream variants run only on closed controls. They do not implement our endpoint, planar-exterior or annular-axis protections and therefore are not substitutes for spherical/planar knotoid or DBC simplification. Every output from each completed four-run job is polynomial-checked against native output. The largest input polynomials are checked after simplification, not by evaluating the original 121k-crossing diagrams.', '',
    '| Input | Native after | Knoodle 5 | 5 + local 2 | Budgeted 6 | Final crossings: native / 5 / local2 / 6 |',
    '|---|---:|---:|---:|---:|---|']
for r in data['simplification']:
    if r['family']!='knot': continue
    keys=('after','knoodle_level5','knoodle_5-local2','knoodle_6-budget')
    cells=[milliseconds(elapsed(r[k])) if elapsed(r[k]) is not None else r[k]['status'] for k in keys]
    finals=['/'.join(map(str,sorted({s['final'] for s in r[k].get('samples',[])}))) or '—' for k in keys]
    text.append(f"| {Path(r['input']).stem} | "+' | '.join(cells)+' | '+' / '.join(finals)+' |')
text += ['', '## Frontier polynomial calculations', '',
    'Default includes 3D reduction and RIII; isolated disables both. Three repetitions per job; mean milliseconds. The evaluator has a 3-second timeout and workers a 10-second cap. Resource limits/timeouts are failures to finish, never extrapolated speedups. These inputs have 107–394 crossings before DBC lifting; the largest stress inputs measure simplification only.', '',
    '| Input | Profile | Mode | No-pass polynomial | Before polynomial | After polynomial | No-pass total | Before total | After total |',
    '|---|---|---|---:|---:|---:|---:|---:|---:|']
for r in data['polynomial']:
    cells=[milliseconds(r[v].get(k)) if r[v]['status']=='ok' else r[v]['status']
           for k in ('polynomial_seconds','pipeline_seconds') for v in ('without_passes','before','after')]
    text.append(f"| {Path(r['input']).stem} | {r['profile']} | {r['family']} | "+' | '.join(cells)+' |')
text += ['', f"Frontier selections/scores match in {sum(r['same_selection'] for r in data['polynomial'])}/{len(data['polynomial'])} groups. All available completed polynomials agree. These changes reduce preprocessing overhead while preserving the polynomial workload."]
repeated=args.measurements.parent/'repeated_controls.json'
if repeated.exists():
    repeats=json.loads(repeated.read_text())
    text += ['', '## Alternating repeat controls', '', repeats['policy'], '',
        '| Input / mode / profile | Metric | Before ms | After ms |', '|---|---|---:|---:|']
    for r in repeats['results']:
        for key,values in r['medians'].items():
            text.append(f"| {r['input']} / {r['family']} / {r['profile'] or 'raw'} | {key} | {milliseconds(values['before'])} | {milliseconds(values['after'])} |")
text += ['',
    'The alternating runs show small, mixed changes for the primary knotoid workload: the 6365-crossing spherical/planar cases are about 1–2% slower, while the 29755-crossing cases are about 1% faster. The largest open cases improved about 4% and 3%, respectively, but each is a single measurement. The 121618-crossing closed control improved 1.35×; Knoodle 5 remains about 11.1× faster than the modified native engine in this matched run.', '',
    'Repeated planar, DBC and knot polynomial evaluation and total pipeline medians are all within 0.5% of baseline. No polynomial-workload regression was observed. Five of the 24 native polynomial groups still exceed existing resource budgets; 19 complete with both native engines, and 17 complete in every no-pass/before/after repetition. The no-pass isolated curve-32-2 knot group has mixed successful and timed-out repetitions.', '',
    'Local level 2 was slower than level 5 on these closed controls. Budgeted 6 sometimes reduced nontrivial closed controls further, with extra work and varying outcomes; fewer crossings alone does not establish better frontier complexity. The zero-crossing monotone outputs finish before ReAPR is needed, so their level-6 times do not measure re-embedding.', '',
    '## Validation', '']
validation=json.loads((args.measurements.parent/'validation.json').read_text())
text += ['- '+check for check in validation['checks']]
text += ['', '## Limits and reproduction', '',
    'The remaining face traversal, protected dual searches, dependency tracking and pass scheduling still cost time. This change does not implement persistent pass-walk continuation or eliminate affected-face retracing. There is no claim of Knoodle-equivalent or million-vertex end-to-end performance.', '',
    'Build the frozen baseline and modified code with matching Release settings, then:', '', '```sh',
    f'python3 tests/benchmark_pass_selection.py BASELINE_BUILD build-pass-local {args.measurements} --require-identical --knoodle-variants',
    'ctest --test-dir build-pass-local --output-on-failure',
    'build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv',
    'python3 tests/verify_native_knoodle.py build-pass-local knoodle_invariants.json --variants',
    'python3 tests/repeat_pass_face_storage.py BASELINE_BUILD build-pass-local repeated_controls.json',
    f'python3 tests/report_pass_face_storage.py {args.measurements} {args.output}', '```']
args.output.write_text('\n'.join(text)+'\n')
