#!/usr/bin/env python3
"""Sequential bounded-selection / local-engine timings and Knoodle level 5 controls.

Run after building both revisions with identical compiler/Release settings.
Upstream Knoodle is a closed-knot control, not a valid knotoid/annular reducer.
"""
import argparse
import hashlib
import json
import platform
import subprocess
import tempfile
from pathlib import Path
from benchmark_knoodle_control import run
from benchmark_pass_runtime import run_job


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path, help='baseline build directory')
    parser.add_argument('after', type=Path, help='optimized build directory')
    parser.add_argument('output', type=Path)
    parser.add_argument('--knoodle-variants', action='store_true', help='Also time level 5 + local level 2 and level 6 with one embedding/five rotations')
    parser.add_argument('--legacy', type=Path, help='optional older in-place build for the two regression controls')
    parser.add_argument('--section', choices=['simplification', 'polynomial', 'all'], default='all')
    parser.add_argument('--baseline-commit', help='source revision/provenance of the frozen baseline')
    parser.add_argument('--require-identical', action='store_true',
                        help='require identical raw diagrams and frontier selections (bookkeeping-only optimizations)')
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    binaries = {
        f'{version}_{name}': build.resolve() / 'tests' / name
        for version, build in [('before', args.before), ('after', args.after)]
        for name in ['simplifier_benchmark', 'pass_runtime_benchmark']}
    binaries['knoodle_level5'] = args.after.resolve() / 'tests/knoodle_benchmark'
    if args.legacy:
        binaries['legacy_pass_runtime_benchmark'] = args.legacy.resolve() / 'tests/pass_runtime_benchmark'
    data = dict(platform=platform.platform(), upstream_level=5,
                upstream_commit='88eae5389fcaba0314e87862f1f97c590cf82fda',
                baseline_commit=args.baseline_commit or ((args.before / 'commit.txt').read_text().strip()
                    if (args.before / 'commit.txt').exists() else 'unspecified; use --baseline-commit'),
                require_identical=args.require_identical,
                knoodle_variants=args.knoodle_variants,
                knoodle_budget6=dict(embedding_trials=1, rotation_trials=5, wall_limit_seconds=60),
                build_settings={version: (build / 'CMakeCache.txt').read_text()
                                for version, build in [('before', args.before), ('after', args.after)]},
                policy='Sequential jobs; same projection (.23,.47,1). Raw simplification excludes projection, '
                       'cloning and serialization. Closed knots and inputs up to 100000 crossings: one warmup and three measured samples. '
                       'Larger open diagrams: one sample, 90-second external cap, no extrapolated speedups. '
                       'Polynomial stages: three repetitions, mean timings, 3-second evaluation timeout and '
                       '10-second worker cap. Failures/timeouts are not successful measurements. '
                       'Knoodle level 5 is only applied to closed knots, never open knotoids or DBC lifts.',
                binaries={key: dict(path=str(path), sha256=hashlib.sha256(path.read_bytes()).hexdigest())
                          for key, path in binaries.items()}, simplification=[], polynomial=[])
    def save():
        args.output.write_text(json.dumps(data, indent=2) + '\n')

    if args.section in ('simplification', 'all'):
        paths = [root / 'knoodle_runtime_inputs' / f'monotone-{n}.xyz' for n in (128, 256, 512, 1024)]
        paths += [root / 'pass_runtime_inputs' / f'curve-{name}.xyz' for name in ('32-1', '32-2', '60-0')]
        with tempfile.TemporaryDirectory(prefix='native-pass-benchmark-') as directory:
            directory = Path(directory)
            for path in paths:
                for family in ('knot', 'sphere', 'plane'):
                    original = directory / 'input.pd'
                    exported = run([binaries['before_simplifier_benchmark'], path, family, 'none', 1, original], 25)
                    assert exported['status'] == 'ok', exported
                    initial = exported['samples'][0]['initial']
                    repeats, limit = (4, 90) if initial <= 100000 or family == 'knot' else (1, 90)
                    row = dict(input=str(path.relative_to(root)), family=family, initial=initial,
                               sha256=hashlib.sha256(path.read_bytes()).hexdigest())
                    for version in ('before', 'after'):
                        output = directory / (version + '.pd')
                        if output.exists():
                            output.unlink()
                        result = run([binaries[version + '_simplifier_benchmark'], path,
                                      family, 'native', repeats, output], limit)
                        if repeats == 1 and result['status'] == 'ok':
                            result['single_seconds'] = result['samples'][0]['seconds']
                        if output.exists():
                            result['diagram_sha256'] = hashlib.sha256(output.read_bytes()).hexdigest()
                        row[version] = result
                    if all('diagram_sha256' in row[v] for v in ('before', 'after')):
                        row['identical_diagram'] = row['before']['diagram_sha256'] == row['after']['diagram_sha256']
                    if args.require_identical:
                        assert all(row[v]['status']=='ok' for v in ('before', 'after')) and row.get('identical_diagram'), row
                    if family == 'knot':
                        presets = [('knoodle_level5', '5')]
                        if args.knoodle_variants:
                            presets += [('knoodle_5-local2', '5-local2'), ('knoodle_6-budget', '6-budget')]
                        def polynomial(pd):
                            process = subprocess.run([str(args.after.resolve() / 'src/polynomial_invariant'),
                                '--input-format=pd', '--closure-method=direct', '--polynomial-method=frontier',
                                '--no-diagram-simplification', '--timeout=10', str(pd)],
                                capture_output=True, text=True, timeout=15, check=True)
                            lines = [line for line in process.stdout.splitlines() if line.startswith('Polynomial:')]
                            assert len(lines)==1 and 'TIMEOUT' not in lines[0], process.stdout + process.stderr
                            return lines[0]
                        reference = polynomial(directory / 'after.pd') if args.knoodle_variants else None
                        for label, preset in presets:
                            output = directory / (preset + '.pd')
                            row[label] = run([binaries['knoodle_level5'], str(original)+'.tsv', preset, 4,
                                              output if args.knoodle_variants else '-'], 60)
                            if row[label]['status']=='ok' and args.knoodle_variants:
                                values = [polynomial(Path(str(output)+(f'.{i}' if i else ''))) for i in range(4)]
                                assert all(value==reference for value in values), (row, values, reference)
                                row[label]['polynomials'] = values
                                row[label]['native_polynomial'] = reference
                                row[label]['all_invariants_match'] = True
                        assert row['knoodle_level5']['status'] == 'ok', row
                        assert 'previous_control_settings_identical=true' in row['knoodle_level5']['stderr']
                    else:
                        row['knoodle_level5'] = {'status': 'not_applicable',
                                                'reason': 'No endpoint/planar/annular protections in this upstream control.'}
                    data['simplification'].append(row)
                    save()
                    print('simplification', path.stem, family,
                          *[(v, row[v]['status'], row[v].get('median_seconds', row[v].get('single_seconds')))
                            for v in ('before', 'after')], flush=True)

    if args.section in ('polynomial', 'all'):
        for name in ('32-1', '32-2', '60-0'):
            path = root / 'pass_runtime_inputs' / f'curve-{name}.xyz'
            case = dict(path=str(path))
            for profile in ('default', 'isolated'):
                for family in ('knot', 'sphere', 'plane', 'dbc'):
                    row = dict(input=str(path.relative_to(root)), family=family, profile=profile)
                    for version, passes in [('without_passes', False), ('before', True), ('after', True)]:
                        binary = binaries[('after' if version == 'after' else 'before') + '_pass_runtime_benchmark']
                        row[version] = run_job(binary, case, family, passes, profile, 'frontier', 3, 3)
                    if args.legacy and profile == 'default' and (name, family) in [('32-2','dbc'), ('60-0','knot')]:
                        row['legacy'] = run_job(binaries['legacy_pass_runtime_benchmark'], case, family, True, profile, 'frontier', 3, 3)
                    completed = [row[v]['polynomial'] for v in ('without_passes', 'before', 'after', 'legacy')
                                 if v in row and 'polynomial' in row[v]]
                    polynomials = set(completed)
                    assert len(polynomials) <= 1, row
                    row['completed_polynomials_match'] = len(polynomials) == 1 if len(completed)>=2 else None
                    row['same_selection'] = row['before'].get('selection') == row['after'].get('selection')
                    if args.require_identical:
                        assert all('selection' in row[v] for v in ('before', 'after')) and row['same_selection'], row
                    def selected_cost(result):
                        choice = result['selection']
                        prefix = 'candidate' if choice['kept_candidate'] else 'baseline'
                        work = choice[prefix + '_log_work']
                        return choice[prefix + '_width'], float('-inf') if work is None else work
                    if all('selection' in row[v] for v in ('before', 'after')):
                        old_cost, new_cost = selected_cost(row['before']), selected_cost(row['after'])
                        row['selected_cost_nonworsening'] = all(n <= o for n, o in zip(new_cost, old_cost))
                        assert row['selected_cost_nonworsening'], row
                    data['polynomial'].append(row)
                    save()
                    print('polynomial', name, profile, family,
                          *[(v, row[v]['status']) for v in ('without_passes', 'before', 'after')], flush=True)
    save()


if __name__ == '__main__':
    main()
