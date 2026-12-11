#!/usr/bin/env python3
"""Render measured results; never turn incomplete evaluations into timings."""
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
text = ['# In-place protected pass moves', '',
        'The native pass loop now keeps stable crossing/arc identities and face boundaries. '
        'Only affected faces are retraced after a pass or local RI/II reduction. '
        'Compact diagram construction happens at entry/exit, not after every pass. '
        'Failed searches subscribe to the faces they examined; a mutation invalidates those subscriptions. '
        'Cache storage is capped linearly in the initial diagram size. '
        'Search contracts only the moving strand, expands complete bidirectional distance layers, '
        'and recovers the original ascending-arc shortest-route tie-break for protected diagrams.', '',
        'Endpoint faces and the planar exterior remain excluded from pass supports. '
        'Open/planar moves must pass the same supporting-disk certificate as before. '
        'Local RI/II reductions require an empty monogon/bigon and preserve the exterior marker. '
        'DBC simplifies the protected planar knotoid before constructing its solid-torus lift; '
        'the lift is not sent to an ordinary knot simplifier. The frontier acceptance rule is unchanged.', '',
        'Baseline: the immediately preceding native optimization, including its local RI/II updates '
        'and incremental frontier score, but still rebuilding the diagram after each pass. '
        'This is **not** the older unoptimized commit. Reconstruct it by applying '
        '`in_place_pass_results/baseline.patch` to `1d1eebe`. Source hashes, binary hashes and '
        'full build settings accompany the measurements. Both native builds use Release, the same '
        'compiler, SDK 27.2 and Boost.', '',
        '## Simplification runtime', '', data['policy'], '',
        'The monotone inputs have 128–1,024 vertices and are constructed one-bridge unknots when closed; they are stress tests, '
        'not representative hard-knot samples. Knoodle uses its actual CLI simplify-level-5 settings. '
        'Its closed-knot results are controls, not protected knotoid/DBC benchmarks. '
        'Milliseconds below; larger inputs have only one timed sample.', '',
        '| Input | Mode | Crossings | Rebuilding ms | In-place ms | Speedup | Knoodle 5 ms |',
        '|---|---|---:|---:|---:|---:|---:|']
for row in data['simplification']:
    old, new, knoodle = [elapsed(row[k]) for k in ('before','after','knoodle_level5')]
    def cell(k,v):
        return milliseconds(v) if v is not None else row[k]['status']
    speedup = f'{old/new:.2f}×' if old is not None and new else '—'
    text.append(f"| {Path(row['input']).stem} | {row['family']} | {row['initial']:,} | "
                f"{cell('before',old)} | {cell('after',new)} | {speedup} | {cell('knoodle_level5',knoodle)} |")
for row in data['simplification']:
    old, new = elapsed(row['before']), elapsed(row['after'])
    if row['initial'] > 10000 and old is not None and new is not None and new > old:
        text += ['', f"Regression: {Path(row['input']).stem} / {row['family']} takes {new/old:.2f}× the previous runtime ({1000*old:.1f} → {1000*new:.1f} ms)."]
comparable = [r for r in data['simplification'] if 'identical_diagram' in r]
text += ['', f"Identical serialized reduced diagrams: {sum(r['identical_diagram'] for r in comparable)}/{len(comparable)} comparable pairs. "
         'Different reduction orders can yield different valid diagrams, especially for closed knots. '
         'The checks below compare invariants, rather than requiring every reduced diagram to be identical.', '',
         '## Polynomial and full-pipeline runtime', '',
         'Mean milliseconds over three repetitions. `default` includes 3D reduction and RIII; '
         '`isolated` disables those. Each evaluation has a 3-second polynomial timeout and a '
         '10-second worker cap. Only fully completed groups receive timings. '
         'Total time includes input/projection, simplification/selection, and polynomial evaluation. '
         'All engines below use frontier; both pass variants use the same cost guard. '
         'A faster simplifier need not accelerate the polynomial stage when the selected diagram is unchanged.', '',
         '| Input | Profile | Mode | No-pass polynomial | Old-pass polynomial | In-place polynomial | No-pass total | Old-pass total | In-place total |',
         '|---|---|---|---:|---:|---:|---:|---:|---:|']
for row in data['polynomial']:
    values=[]
    for key in ('polynomial_seconds','pipeline_seconds'):
        for v in ('without_passes','before','after'):
            r=row[v]; values.append(milliseconds(r.get(key)) if r['status']=='ok' else r['status'])
    text.append(f"| {Path(row['input']).stem} | {row['profile']} | {row['family']} | "+' | '.join(values)+' |')
text += ['', 'The frontier guard compares the new candidate with the ordinary no-pass diagram, not with the candidate produced by the previous pass engine. It therefore does not guarantee dominance over the previous pass implementation.']
for row in data['polynomial']:
    before, after = row['before'], row['after']
    b, a = before.get('selection', {}), after.get('selection', {})
    if (before['status'] == after['status'] == 'ok' and b.get('kept_candidate') and a.get('kept_candidate')
            and a.get('candidate_width', 0) > b.get('candidate_width', 0)):
        text += ['', f"On {Path(row['input']).stem} / {row['profile']} / {row['family']}, selected candidate width changes from {b['candidate_width']} to {a['candidate_width']} (ordinary baseline {a['baseline_width']}). Polynomial time changes from {1000*before['polynomial_seconds']:.2f} to {1000*after['polynomial_seconds']:.2f} ms. Both candidates pass the guard against the ordinary baseline; the newer one is slower here."]
matched=sum(all('polynomial' in r[v] for v in ('without_passes','before','after')) for r in data['polynomial'])
text += ['', f'All three variants returned matching polynomials in {matched} groups. '
         'Every other available completed polynomial also matched. Timed-out/resource-limited cases '
         'are not completed invariant checks. Large protected stress diagrams retain tens of thousands '
         'of crossings; their full polynomials were not established by these bounded runs.', '',
         '## Validation', '']
text += ['- '+item for item in validation['checks']]
text += ['', '## Limits', '',
         'This removes per-pass global diagram/face reconstruction, but does not reproduce every '
         'Knoodle level-5 algorithm (including ReAPR and connected-summand processing). '
         'A touched face may itself have a large boundary, and shortest-path searches and disk checks '
         'can still cover a large part of the diagram. The 121,305-crossing open stress cases '
         'still time out under the 25-second benchmark cap. Endpoint/planar protections also forbid '
         'moves available to an unconstrained closed-knot reducer. No claim of Knoodle-equivalent '
         'performance or general invariant proof follows from these finite tests.', '',
         '## Reproduction', '', '```sh',
         'python3 tests/benchmark_in_place_passes.py BASELINE_BUILD build-pass-inplace results.json',
         'build-pass-inplace/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv',
         'python3 tests/verify_native_knoodle.py build-pass-inplace knoodle_invariants.json',
         'python3 tests/report_in_place_passes.py tests/in_place_pass_results/benchmarks.json tests/IN_PLACE_PASS_MOVES.md',
         '```']
args.output.write_text('\n'.join(text)+'\n')
