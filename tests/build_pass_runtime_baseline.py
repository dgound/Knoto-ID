#!/usr/bin/env python3
"""Link the current timing driver against a frozen baseline's production code.

Recompile the three translation units affected by the optimization. Other
objects may be reused only when every other production source/header is equal.
This adds arrow-mode timing support without changing the baseline engine.
"""
import argparse,hashlib,json,shlex,subprocess
from pathlib import Path
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('snapshot',type=Path,help='frozen build with source/src and tests directories')
parser.add_argument('build',type=Path)
args=parser.parse_args()
root=Path(__file__).resolve().parent.parent
build=args.build.resolve(); snapshot=args.snapshot.resolve(); source=snapshot/'source/src'
changed={'DecoratedFrontier.hh','InPlacePassMoves.hh','PassMoveDependencies.hh'}
for path in (root/'src').iterdir():
    if path.suffix in ('.cpp','.hh','.h') and path.name not in changed:
        assert (source/path.name).read_bytes()==path.read_bytes(),path
out=snapshot/'arrow_driver';out.mkdir(exist_ok=True)
flags=(build/'src/CMakeFiles/planardiagram_objects.dir/flags.make').read_text().split('CXX_FLAGS = ',1)[1].splitlines()[0]
link=shlex.split((build/'tests/CMakeFiles/pass_runtime_benchmark.dir/link.txt').read_text())
compiler=link[0]
common=[compiler,*shlex.split(flags),'-I'+str(source),'-I/opt/homebrew/include','-I'+str(build)]
replacements={}
for name,target in [('PlanarDiagram','planardiagram'),('PolynomialInvariant','polynomialinvariant'),('DoubleBranchedCover','doublebranchedcover')]:
    output=out/(name+'.o')
    subprocess.run(common+['-c',str(source/(name+'.cpp')),'-o',str(output)],check=True)
    replacements['../src/CMakeFiles/'+target+'_objects.dir/'+name+'.cpp.o']=str(output)
output=out/'BenchmarkPassRuntime.o'
subprocess.run(common+['-c',str(root/'tests/BenchmarkPassRuntime.cpp'),'-o',str(output)],check=True)
replacements['CMakeFiles/pass_runtime_benchmark.dir/BenchmarkPassRuntime.cpp.o']=str(output)
link=[replacements.get(part,part) for part in link]
link[link.index('-o')+1]=str(snapshot/'tests/pass_runtime_benchmark')
subprocess.run(link,cwd=build/'tests',check=True)
(snapshot/'arrow_driver/provenance.json').write_text(json.dumps(dict(
    flags=flags,compiler=compiler,driver_sha256=hashlib.sha256((root/'tests/BenchmarkPassRuntime.cpp').read_bytes()).hexdigest(),
    baseline_commit=(snapshot/'commit.txt').read_text().strip(),recompiled=list(replacements),
    policy='Frozen production sources; current timing driver adds sphere-arrow/plane-arrow. Unchanged objects source-verified before reuse.'),indent=2)+'\n')
