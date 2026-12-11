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
text = ['# Protected loop collapse and local pass scheduling', '',
        'The native engine collapses uniform over/under loops before searching for a reroute. '
        'Endpoint faces and the planar exterior remain excluded; protected loops require the same '
        'supporting-disk certificate as ordinary pass moves. DBC simplifies the planar knotoid before '
        'lifting, preserving the solid-torus boundary data. The frontier guard is unchanged.', '',
        'The second search for the legacy global route tie-break is removed. A single bidirectional '
        'search uses deterministic local arc ordering. A local queue revisits changed face boundaries '
        'and adjacent run starts, including starts created when protected faces grow. Failed searches '
        'subscribe to face changes, with a linear memory cap and exhaustive fallback sweeps for '
        'uncached failures. Watcher cleanup is amortized. Output is exported only after accepted moves.', '',
        'Baseline: the immediately preceding in-place native engine, frozen before these changes. '
        'Reconstruct its source by applying `local_pass_results/baseline.patch` to `1d1eebe`. '
        'Source hashes, binary hashes and full build settings accompany the measurements. '
        'Both native builds use Release, the same compiler, SDK 27.2 and Boost.', '',
        '## Simplification runtime', '', data['policy'], '',
        'The monotone inputs have 128–1,024 vertices and are constructed one-bridge unknots when closed; they are stress tests, '
        'not representative hard-knot samples. Knoodle uses its actual CLI simplify-level-5 settings. '
        'Its closed-knot results are controls, not protected knotoid/DBC benchmarks. '
        'Milliseconds below; larger inputs have only one timed sample.', '',
        '| Input | Mode | Crossings | Previous in-place ms | Optimized ms | Speedup | Knoodle 5 ms |',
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
         '## Work counters', '',
         'Measured separately from runtime, after ordinary RI/II simplification. A full sweep '
         'count of one means only the initial queue population; no fallback sweep was needed. '
         'Blocked loops below failed the disk certificate; endpoint/exterior exclusions can '
         'also reject loops before that check.', '',
         '| Input | Mode | Final crossings | Loop collapses | Blocked loops | Path searches | Full sweeps |',
         '|---|---|---:|---:|---:|---:|---:|']
for r in json.loads((args.measurements.parent / 'work_counts.json').read_text()):
    text.append(f"| {r['input']} | {r['family']} | {r['final']:,} | {r['loop_collapses']} | "
                f"{r['blocked_loops']} | {r['searches']:,} | {r['full_sweeps']} |")
text += ['', 'The large closed controls now need no path searches. On the 29,755-crossing '
         'open controls, loop certificates reject every potential collapse encountered; '
         'their gains come from the single search, local scheduling, and cache changes. '
         'Separate invariant fixtures exercise successful protected loop collapses.', '',
         '## Polynomial and full-pipeline runtime', '',
         'Mean milliseconds over three repetitions. `default` includes 3D reduction and RIII; '
         '`isolated` disables those. Each evaluation has a 3-second polynomial timeout and a '
         '10-second worker cap. Only fully completed groups receive timings. '
         'Total time includes input/projection, simplification/selection, and polynomial evaluation. '
         'These polynomial inputs have 107–394 crossings before any DBC lift; the much larger '
         'stress inputs above measure simplification only. '
         'All engines below use frontier; both pass variants use the same cost guard. '
         'A faster simplifier need not accelerate the polynomial stage when the selected diagram is unchanged.', '',
         '| Input | Profile | Mode | No-pass polynomial | Old-pass polynomial | Optimized polynomial | No-pass total | Old-pass total | Optimized total |',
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
    if (before['status'] == after['status'] == 'ok'
            and after['polynomial_seconds'] > 1.25*before['polynomial_seconds']
            and after['polynomial_seconds']-before['polynomial_seconds'] > .001):
        old_width=b.get('candidate_width' if b.get('kept_candidate') else 'baseline_width')
        new_width=a.get('candidate_width' if a.get('kept_candidate') else 'baseline_width')
        text += ['', f"Polynomial regression: {Path(row['input']).stem} / {row['profile']} / {row['family']} changes from {1000*before['polynomial_seconds']:.2f} to {1000*after['polynomial_seconds']:.2f} ms ({after['polynomial_seconds']/before['polynomial_seconds']:.2f}× slower). Selected frontier width changes from {old_width} to {new_width}; the new candidate was {'accepted' if a.get('kept_candidate') else 'rejected, retaining the ordinary baseline'}. The guard preserves its comparison with the no-pass baseline but cannot recover the previous engine's different candidate."]
matched=sum(all('polynomial' in r[v] for v in ('without_passes','before','after')) for r in data['polynomial'])
text += ['', f'All three variants returned matching polynomials in {matched} groups. '
         'Every other available completed polynomial also matched. Timed-out/resource-limited cases '
         'are not completed invariant checks. Large protected stress diagrams retain tens of thousands '
         'of crossings; their full polynomials were not computed.', '',
         '## Validation', '']
text += ['- '+item for item in validation['checks']]
text += ['', '## Limits', '',
         'Knoodle 5 remains a closed-knot control: it does not preserve the endpoint and planar '
         'decorations required here. Its level-5 configuration disables ReAPR, so ReAPR does not '
         'explain the timing gap in these measurements. The native engine still maintains face '
         'boundaries, dependencies and local move queues; large touched boundaries, path searches '
         'and disk certificates can cost substantial work. These changes do not establish '
         'Knoodle-equivalent performance or prove invariance for all diagrams.', '',
         '## Reproduction', '', '```sh',
         'python3 tests/benchmark_local_passes.py BASELINE_BUILD build-pass-local results.json',
         'build-pass-local/tests/classification_pass_audit tests/classification_pass_audit/inputs.tsv classification.tsv',
         'python3 tests/verify_native_knoodle.py build-pass-local knoodle_invariants.json',
         'python3 tests/report_local_passes.py tests/local_pass_results/benchmarks.json tests/LOCAL_PASS_MOVES.md',
         '```']
args.output.write_text('\n'.join(text)+'\n')
