#!/usr/bin/env python3
"""Sequential old/new native timings, exact PD comparisons, and Knoodle level 5.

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
    parser.add_argument('--section', choices=['simplification', 'polynomial', 'all'], default='all')
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    binaries = {
        f'{version}_{name}': build.resolve() / 'tests' / name
        for version, build in [('before', args.before), ('after', args.after)]
        for name in ['simplifier_benchmark', 'pass_runtime_benchmark']}
    binaries['knoodle_level5'] = args.after.resolve() / 'tests/knoodle_benchmark'
    data = dict(platform=platform.platform(), upstream_level=5,
                upstream_commit='88eae5389fcaba0314e87862f1f97c590cf82fda',
                baseline_commit='1d1eebe',
                build_settings={version: (build / 'CMakeCache.txt').read_text()
                                for version, build in [('before', args.before), ('after', args.after)]},
                policy='Sequential jobs; same projection (.23,.47,1). Raw simplification excludes projection, '
                       'cloning and serialization. Up to 10000 crossings: one warmup and three measured samples. '
                       'Larger diagrams: one sample, 25-second external cap, no extrapolated speedups. '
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
                    repeats, limit = (4, 60) if initial <= 10000 else (1, 25)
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
                        assert row['identical_diagram'], row
                    if family == 'knot':
                        row['knoodle_level5'] = run([binaries['knoodle_level5'], str(original)+'.tsv', 5, 4, '-'], 25)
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
                    completed = [row[v]['polynomial'] for v in ('without_passes', 'before', 'after')
                                 if 'polynomial' in row[v]]
                    polynomials = set(completed)
                    assert len(polynomials) <= 1, row
                    row['completed_polynomials_match'] = len(polynomials) == 1 if len(completed)>=2 else None
                    for key in ('selection', 'final'):
                        if key in row['before'] and key in row['after']:
                            assert row['before'][key] == row['after'][key], row
                    data['polynomial'].append(row)
                    save()
                    print('polynomial', name, profile, family,
                          *[(v, row[v]['status']) for v in ('without_passes', 'before', 'after')], flush=True)
    save()


if __name__ == '__main__':
    main()
