#!/usr/bin/env python3
"""Compare native and actual Knoodle level-5 output Jones polynomials for closed controls."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path
from benchmark_knoodle_control import run

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('build', type=Path)
parser.add_argument('output', type=Path)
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
        result = run([build / 'tests/knoodle_benchmark', str(initial)+'.tsv', 5, 1, upstream], 30)
        assert result['status'] == 'ok', result
        values = []
        for output in (native, upstream):
            process = subprocess.run([str(build / 'src/polynomial_invariant'), '--input-format=pd',
                                      '--closure-method=direct', '--polynomial-method=frontier',
                                      '--no-diagram-simplification', '--timeout=10', str(output)],
                                     text=True, capture_output=True, timeout=15, check=True)
            lines = [line for line in process.stdout.splitlines() if line.startswith('Polynomial:')]
            assert len(lines) == 1 and 'TIMEOUT' not in lines[0], process.stdout + process.stderr
            values.append(lines[0])
        assert values[0] == values[1], (path, values)
        rows.append(dict(input=str(path.relative_to(root)), native=values[0], knoodle_level5=values[1], match=True))
        print(path.stem, values[0], flush=True)
        args.output.write_text(json.dumps(rows, indent=2)+'\n')
