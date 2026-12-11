#!/usr/bin/env python3
"""Matched native before/after timings for protected knotoids and decorated invariants."""
import argparse
import hashlib
import json
import platform
import tempfile
from pathlib import Path
from benchmark_knoodle_control import run
from benchmark_pass_runtime import run_job

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('before',type=Path)
parser.add_argument('after',type=Path)
parser.add_argument('output',type=Path)
args=parser.parse_args()
root=Path(__file__).resolve().parent
builds={v:getattr(args,v).resolve() for v in ('before','after')}
data=dict(baseline_commit=(args.before/'commit.txt').read_text().strip(),platform=platform.platform(),
    policy='Sequential jobs with alternating before/after order. Same projection (.23,.47,1). '
           'Raw simplification excludes projection, copying and serialization; one warmup plus three measured samples '
           'below 100000 crossings; one sample above that size, with a 90-second worker cap. '
           'Polynomial timings include engine construction (and the DBC lift), using three repetitions and mean timings. '
           'The evaluator timeout is 3 seconds; worker cap 10 seconds. Failed/partial jobs are not successful timings. '
           'Default includes 3D reduction and RIII; isolated disables both. Native knotoids are primary; closed cases '
           'are polynomial regression/closure-compatibility controls. No box-knot inputs.',
    build_settings={v:(b/'CMakeCache.txt').read_text() for v,b in builds.items()},
    binaries={v:{name:hashlib.sha256((b/'tests'/name).read_bytes()).hexdigest()
                 for name in ('simplifier_benchmark','pass_runtime_benchmark')} for v,b in builds.items()},
    simplification=[],polynomial=[])
def save(): args.output.write_text(json.dumps(data,indent=2)+'\n')
paths=[root/'knoodle_runtime_inputs'/f'monotone-{n}.xyz' for n in (128,256,512,1024)]
paths += [root/'pass_runtime_inputs'/f'curve-{n}.xyz' for n in ('32-1','32-2','60-0')]
with tempfile.TemporaryDirectory(prefix='protected-search-benchmark-') as temporary:
    for path in paths:
        for family in ('sphere','plane'):
            original=run([builds['before']/'tests/simplifier_benchmark',path,family,'none',1,'-'],25)
            assert original['status']=='ok',original
            initial=original['samples'][0]['initial']; repeats=1 if initial>100000 else 4
            row=dict(input=str(path.relative_to(root)),family=family,initial=initial,
                     input_sha256=hashlib.sha256(path.read_bytes()).hexdigest())
            order=('before','after') if len(data['simplification'])%2==0 else ('after','before')
            row['run_order']=order
            for version in order:
                output=Path(temporary)/(version+'.pd')
                output.unlink(missing_ok=True)
                result=run([builds[version]/'tests/simplifier_benchmark',path,family,'native',repeats,output],90)
                if repeats==1 and result['status']=='ok': result['single_seconds']=result['samples'][0]['seconds']
                if output.exists(): result['diagram_sha256']=hashlib.sha256(output.read_bytes()).hexdigest()
                row[version]=result
            row['identical_diagram']=all(row[v]['status']=='ok' for v in builds) and row['before'].get('diagram_sha256')==row['after'].get('diagram_sha256')
            data['simplification'].append(row); save()
            assert row['identical_diagram'],row
            print('raw',path.stem,family,{v:row[v].get('median_seconds',row[v].get('single_seconds')) for v in builds},flush=True)
for name in ('32-1','32-2','60-0'):
    path=root/'pass_runtime_inputs'/f'curve-{name}.xyz'
    for profile in ('default','isolated'):
        for family in ('sphere','plane','dbc','sphere-arrow','plane-arrow','knot'):
            row=dict(input=str(path.relative_to(root)),profile=profile,family=family)
            variants=[('without_passes','before',False),('before','before',True),
                      ('after_without_passes','after',False),('after','after',True)]
            if len(data['polynomial'])%2: variants.reverse()
            row['run_order']=[v[0] for v in variants]
            for label,version,passes in variants:
                row[label]=run_job(builds[version]/'tests/pass_runtime_benchmark',dict(path=str(path)),family,passes,profile,'frontier',3,3)
            values={row[label]['polynomial'] for label,_,_ in variants if 'polynomial' in row[label]}
            row['completed_polynomials_match']=len(values)==1 if values else None
            row['same_selection']=row['before'].get('selection')==row['after'].get('selection')
            data['polynomial'].append(row);save()
            assert len(values)<=1 and row['same_selection'] and 'selection' in row['before'],row
            print('polynomial',name,profile,family,{label:row[label]['status'] for label,_,_ in variants},flush=True)
save()
