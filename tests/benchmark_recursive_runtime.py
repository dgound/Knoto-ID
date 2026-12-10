#!/usr/bin/env python3
"""Matched exact frontier versus RI/II-simplifying recursion, same preprocessed PD."""
import argparse
import hashlib
import json
import math
import platform
import statistics
import subprocess
from pathlib import Path
from benchmark_pass_runtime import generate_inputs, run_job


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('binary',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--profile',choices=['default','isolated'],default='default')
    p.add_argument('--cases',nargs='+')
    p.add_argument('--families',nargs='+',choices=['knot','sphere','plane','dbc'],default=['knot','sphere','plane','dbc'])
    p.add_argument('--passes',nargs='+',type=int,choices=[0,1],default=[0,1])
    p.add_argument('--timeout',type=int,default=5)
    p.add_argument('--rounds',type=int,default=3)
    a=p.parse_args()
    if a.timeout<1 or a.rounds<1:p.error('Positive timeout and rounds required')
    binary=a.binary.resolve()
    cases=generate_inputs(Path(__file__).parent/'pass_runtime_inputs')
    if a.cases:
        cases=[c for c in cases if c['name'] in a.cases]
        if len(cases)!=len(set(a.cases)):p.error('Unknown case')
    methods=['frontier','recursive-simplify']
    data=dict(platform=platform.platform(),machine=platform.machine(),binary=str(binary),
              binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),cases=cases,
              projection=[.23,.47,1],seed=1,profile=a.profile,timeout_seconds=a.timeout,
              rounds=a.rounds,warmup_rounds=1,batch_target_seconds=.1,
              methods=methods,frontier_state_budget=65536,frontier_coefficient_budget=4194304,
              timing='C++ steady_clock, fresh identical seeded preprocessing for both methods; polynomial includes engine construction and DBC lift',
              scope='recursive-simplify: exact RI/II reductions at every branch; no branch pass moves, ReAPR, or connected-sum factorization',results=[])
    def save(): a.output.write_text(json.dumps(data,indent=2)+'\n')
    def verify(r):
        values={s['polynomial_sha256'] for v in r['variants'].values() for s in [v['warmup']]+v['samples'] if 'polynomial_sha256' in s}
        if len(values)>1:
            save();raise RuntimeError(f'Polynomial mismatch: {r}')
        finals={s['final'] for v in r['variants'].values() for s in [v['warmup']]+v['samples'] if 'final' in s}
        if len(finals)>1:raise RuntimeError('Preprocessing differs between methods/repetitions')
        r['polynomial_match']=True if all(any('polynomial_sha256' in s for s in [v['warmup']]+v['samples']) for v in r['variants'].values()) else None
    for case in cases:
        for family in a.families:
            for passes in a.passes:
                r=dict(case=case['name'],family=family,profile=a.profile,passes=bool(passes),variants={})
                data['results'].append(r)
                order=methods if len(data['results'])%2 else methods[::-1]
                for method in order:
                    pilot=run_job(binary,case,family,passes,a.profile,method,a.timeout,1)
                    r['variants'][method]=dict(warmup=pilot,samples=[])
                    save()
                    print(case['name'],family,'passes',passes,method,pilot['status'],pilot.get('final'),pilot.get('polynomial_seconds'),flush=True)
                    if pilot['status'] in ['error','process_error','mixed']:raise RuntimeError(pilot)
                verify(r)
                for round_index in range(a.rounds):
                    for method in order if round_index%2==0 else order[::-1]:
                        v=r['variants'][method];pilot=v['warmup']
                        if pilot['status']!='ok' or any(s['status']!='ok' for s in v['samples']):continue
                        repeats=max(1,min(200,math.ceil(.1/max(pilot['pipeline_seconds'],1e-9))))
                        v['samples'].append(run_job(binary,case,family,passes,a.profile,method,a.timeout,repeats))
                        verify(r);save()
                for v in r['variants'].values():
                    v['status']='ok' if v['samples'] and all(s['status']=='ok' for s in v['samples']) else v['warmup']['status'] if not v['samples'] else 'unstable'
                    if v['status']=='ok':
                        v['median']={k:statistics.median(s[k] for s in v['samples']) for k in ['projection_seconds','simplification_seconds','polynomial_seconds','pipeline_seconds']}
                f,t=[r['variants'][m] for m in methods]
                if f['status']==t['status']=='ok':
                    r['recursive_speedup']={k:f['median'][k]/t['median'][k] for k in ['polynomial_seconds','pipeline_seconds']}
                save();print('PAIR',case['name'],family,passes,f['status'],t['status'],r.get('recursive_speedup',{}),flush=True)

if __name__=='__main__':main()
