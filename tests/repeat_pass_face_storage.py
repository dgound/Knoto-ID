#!/usr/bin/env python3
"""Alternating matched repetitions for face storage, knotoids and polynomial regression controls."""
from pathlib import Path
import argparse
import subprocess, json, statistics
root=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('before',type=Path)
parser.add_argument('after',type=Path)
parser.add_argument('output',type=Path)
args=parser.parse_args()
from benchmark_pass_runtime import run_job
builds={'before':args.before.resolve(),'after':args.after.resolve()}
rows=[]
for name,family,profile,kind in [('monotone-256','sphere',None,'raw'),('monotone-256','plane',None,'raw'),('monotone-512','sphere',None,'raw'),('monotone-512','plane',None,'raw'),('curve-32-2','knot',None,'raw'),('curve-60-0','plane','default','polynomial'),('curve-32-2','dbc','default','polynomial'),('curve-60-0','knot','default','polynomial'),('curve-32-1','dbc','isolated','polynomial')]:
 path=root/'tests'/('knoodle_runtime_inputs' if name.startswith('monotone') else 'pass_runtime_inputs')/f'{name}.xyz'; row=dict(input=name,family=family,profile=profile,kind=kind,blocks=[])
 for block in range(6):
  results={}
  for variant in (('before','after') if block%2==0 else ('after','before')):
   build=builds[variant]
   if kind=='raw':
    proc=subprocess.run([str(build/'tests/simplifier_benchmark'),str(path),family,'native','4' if name.startswith('monotone') else '201','-'],text=True,capture_output=True,check=True)
    values=[float(line.split('\t')[2]) for line in proc.stdout.splitlines()]
    results[variant]=dict(seconds=statistics.median(values[1:]),samples=values[1:])
   else:
    results[variant]=run_job(build/'tests/pass_runtime_benchmark',dict(path=str(path)),family,True,profile,'frontier',3,5)
    assert results[variant]['status']=='ok',results[variant]
  if kind=='polynomial':
   assert results['before']['polynomial']==results['after']['polynomial'] and results['before']['selection']==results['after']['selection'],results
  row['blocks'].append(results)
 if kind=='raw': keys=['seconds']
 else: keys=['polynomial_seconds','pipeline_seconds']
 row['medians']={key:{v:statistics.median(b[v][key] for b in row['blocks']) for v in builds} for key in keys};rows.append(row); print(name,family,profile,row['medians'],flush=True)
args.output.write_text(json.dumps(dict(policy='Six alternating before/after blocks. Raw: one warmup then three measured repetitions for monotone inputs (200 measured for the small curve), median of six worker medians. Polynomial: five repetitions per worker, median of six worker means. All pairs retain equal polynomial and selection.',results=rows),indent=2)+'\n')
