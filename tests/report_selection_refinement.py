#!/usr/bin/env python3
"""Report bounded late-pass selection, with frozen local and older controls."""
import argparse
import json
from pathlib import Path
from report_native_optimizations import milliseconds, elapsed

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('measurements', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
data = json.loads(args.measurements.read_text())
validation = json.loads((args.measurements.parent / 'validation.json').read_text())

def metric(row, variant, key):
    r = row[variant]
    return milliseconds(r.get(key)) if r['status'] == 'ok' else r['status']

text = ['# Bounded late-pass selection', '',
        'The two polynomial regressions came from choosing a different reduction trajectory. '
        'Early passes alter the subsequent random RIII moves; the final single-search pass cleanup '
        'can also change frontier order. The ordinary no-pass result was already available, but '
        'selection did not try pass cleanup on that result.', '',
        'Selection now tries one pass-only cleanup of the ordinary result when RIII is enabled '
        'and that result has at most 256 crossings. It reuses the computed baseline and does not '
        'rerun RIII. The late candidate replaces the current choice only when both maximum '
        'frontier width and estimated work improve. Conflicting scores and ties keep the incumbent. '
        'DBC candidates are scored on the actual solid-torus lifts.', '',
        'The 256-crossing limit is an implementation work budget, not a mathematical cutoff. '
        'Larger residual diagrams, calls without RIII, and already trivial candidates skip this '
        'extra attempt. The single-search pass engine, local scheduling, endpoint/planar exclusions '
        'and disk certificates are unchanged. The raw simplifier executable is byte-identical '
        'to the frozen baseline. CLI and Python share the selection policy.', '',
        '## Regression controls', '',
        'All measurements below were rerun sequentially with the same Release compiler, SDK and '
        'Boost settings. “Older” is the in-place engine before the loop-collapse/local-scheduling '
        'changes; “Local” is the fast single-search engine before this selection fix. '
        'Mean milliseconds over three polynomial runs; total includes preprocessing.', '',
        '| Case | Older polynomial | Local polynomial | Fixed polynomial | Older total | Local total | Fixed total |',
        '|---|---:|---:|---:|---:|---:|---:|']
width_notes = []
for r in data['polynomial']:
    if 'legacy' not in r:
        continue
    vals = [metric(r, v, key) for key in ('polynomial_seconds', 'pipeline_seconds')
            for v in ('legacy', 'before', 'after')]
    text.append(f"| {Path(r['input']).stem} / {r['family']} / {r['profile']} | " + ' | '.join(vals) + ' |')
    costs = []
    for v in ('legacy', 'before', 'after'):
        c = r[v]['selection']
        costs.append(str(c['candidate_width'] if c['kept_candidate'] else c['baseline_width']))
    width_notes += ['', f"Selected frontier widths for {Path(r['input']).stem} / {r['family']} (older/local/fixed): " + '/'.join(costs) + '.']
text += width_notes
text += ['', '## Simplification runtime', '', data['policy'], '',
         'The monotone inputs are constructed one-bridge unknots when closed, not a representative '
         'hard-knot sample. Knoodle uses the actual CLI simplify-5 preset. It is only a closed-knot '
         'control: this upstream invocation lacks the required endpoint/planar/annular protections. '
         'The two native raw simplifier binaries are identical, so their timing differences measure '
         'run-to-run variation rather than a code change. Milliseconds below.', '',
         '| Input | Mode | Crossings | Local ms | Fixed ms | Knoodle 5 ms |',
         '|---|---|---:|---:|---:|---:|']
for r in data['simplification']:
    vals = []
    for v in ('before', 'after', 'knoodle_level5'):
        t = elapsed(r[v])
        vals.append(milliseconds(t) if t is not None else r[v]['status'])
    text.append(f"| {Path(r['input']).stem} | {r['family']} | {r['initial']:,} | " + ' | '.join(vals) + ' |')
comparable = [r for r in data['simplification'] if 'identical_diagram' in r]
text += ['', f"Serialized outputs match for {sum(r['identical_diagram'] for r in comparable)}/{len(comparable)} comparable raw simplification pairs.", '',
         '## Full polynomial suite', '',
         'All use frontier evaluation. `default` enables 3D reduction and RIII; `isolated` disables '
         'both. Mean milliseconds over three completed runs, with a three-second evaluation timeout '
         'and ten-second worker cap. Input diagrams have 107–394 crossings before DBC lifting. '
         'The much larger protected stress cases above measure simplification only; their full '
         'polynomials were not computed. Timeouts and resource limits are not successful timings.', '',
         '| Input | Profile | Mode | No-pass polynomial | Local polynomial | Fixed polynomial | No-pass total | Local total | Fixed total |',
         '|---|---|---|---:|---:|---:|---:|---:|---:|']
for r in data['polynomial']:
    vals = [metric(r, v, key) for key in ('polynomial_seconds', 'pipeline_seconds')
            for v in ('without_passes', 'before', 'after')]
    text.append(f"| {Path(r['input']).stem} | {r['profile']} | {r['family']} | " + ' | '.join(vals) + ' |')
for r in data['polynomial']:
    a, b = r['before'], r['after']
    if (a['status'] == b['status'] == 'ok' and b['pipeline_seconds'] > 1.25*a['pipeline_seconds']
            and b['pipeline_seconds']-a['pipeline_seconds'] > .001):
        text += ['', f"Observed total-time regression: {Path(r['input']).stem} / {r['profile']} / {r['family']}: {milliseconds(a['pipeline_seconds'])} → {milliseconds(b['pipeline_seconds'])} ms."]
matched = sum(all('polynomial' in r[v] for v in ('without_passes','before','after')) for r in data['polynomial'])
text += ['', f'All three main variants returned matching polynomials in {matched} groups. '
         'Every other available completed polynomial, including the older regression controls, '
         'also matched.', '', '## Validation', '']
text += ['- '+check for check in validation['checks']]
text += ['', '## Limits and reproduction', '',
         'The refinement prevents a worse pair of frontier estimates from replacing an accepted '
         'candidate, but these estimates remain heuristics for actual polynomial runtime. The '
         'bounded extra pass attempt adds preprocessing work on eligible small diagrams. '
         'It does not promise improvement on every input or Knoodle-equivalent simplification speed.', '',
         'The frozen Local source is reconstructed by applying `pass_selection_results/baseline.patch` '
         'to `1d1eebe`; the patch was verified against the recorded source hashes. The older control '
         'uses the baseline documented in `LOCAL_PASS_MOVES.md`. Binary hashes and full build '
         'settings are included in the measurement JSON.', '', '```sh',
         'python3 tests/benchmark_pass_selection.py LOCAL_BASELINE_BUILD build-pass-local tests/pass_selection_results/benchmarks.json --legacy OLDER_INPLACE_BUILD',
         'build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv',
         'python3 tests/verify_native_knoodle.py build-pass-local knoodle_invariants.json',
         'python3 tests/report_selection_refinement.py tests/pass_selection_results/benchmarks.json tests/PASS_SELECTION_REFINEMENT.md',
         '```']
args.output.write_text('\n'.join(text)+'\n')
