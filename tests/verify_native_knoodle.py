#!/usr/bin/env python3
"""Compare native and actual Knoodle preset output Jones polynomials for closed controls."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path
from benchmark_knoodle_control import run

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('build', type=Path)
parser.add_argument('output', type=Path)
parser.add_argument('--variants', action='store_true', help='Check level 5, 5-local2 and budgeted 6')
args = parser.parse_args()
build = args.build.resolve()
root = Path(__file__).resolve().parent
paths = [root / 'knoodle_runtime_inputs' / f'monotone-{n}.xyz' for n in (128, 256, 512, 1024)]
paths += [root / 'pass_runtime_inputs' / f'curve-{n}.xyz' for n in ('32-1', '32-2', '60-0')]
rows = []
with tempfile.TemporaryDirectory(prefix='native-knoodle-invariants-') as directory:
    directory = Path(directory)
    for path in paths:
        initial, native, upstream = [directory / name for name in ('input.pd', 'native.pd', 'knoodle.pd')]
        for method, output in [('none', initial), ('native', native)]:
            result = run([build / 'tests/simplifier_benchmark', path, 'knot', method, 1, output], 30)
            assert result['status'] == 'ok', result
        values = []
        def polynomial(output):
            process = subprocess.run([str(build / 'src/polynomial_invariant'), '--input-format=pd',
                                      '--closure-method=direct', '--polynomial-method=frontier',
                                      '--no-diagram-simplification', '--timeout=10', str(output)],
                                     text=True, capture_output=True, timeout=15, check=True)
            lines = [line for line in process.stdout.splitlines() if line.startswith('Polynomial:')]
            assert len(lines) == 1 and 'TIMEOUT' not in lines[0], process.stdout + process.stderr
            return lines[0]
        reference = polynomial(native)
        variants = {}
        for preset in (('5', '5-local2', '6-budget') if args.variants else ('5',)):
            result = run([build / 'tests/knoodle_benchmark', str(initial)+'.tsv', preset, 1, upstream], 60)
            assert result['status'] == 'ok', result
            value = polynomial(upstream)
            assert reference == value, (path, preset, reference, value)
            variants[preset] = dict(polynomial=value, match=True, run=result)
        rows.append(dict(input=str(path.relative_to(root)), native=reference, variants=variants, match=True))
        print(path.stem, reference, flush=True)
        args.output.write_text(json.dumps(rows, indent=2)+'\n')
