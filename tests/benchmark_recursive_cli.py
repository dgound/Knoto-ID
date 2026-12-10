#!/usr/bin/env python3
"""Whole-command cross-check of the recursive/frontier stage benchmark."""
import argparse,hashlib,json,statistics,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('binary',type=Path);p.add_argument('reference',type=Path);p.add_argument('output',type=Path)
    p.add_argument('--cases',nargs='+',default=['curve-32-1','curve-32-2','curve-60-0'])
    a=p.parse_args();reference=json.loads(a.reference.read_text());cases={c['name']:c for c in reference['cases']}
    data=dict(binary=str(a.binary.resolve()),binary_sha256=hashlib.sha256(a.binary.read_bytes()).hexdigest(),
              reference=str(a.reference.resolve()),timing='Whole command wall clock',rounds=3,warmup_rounds=1,results=[])
    def run(r,method):
        command=[str(a.binary.resolve()),'--input-format=xyz','--projection=0.23,0.47,1','--seed=1',
                 '--timeout=5','--polynomial-method='+method,'--closure-method='+('direct' if r['family']=='knot' else 'open')]
        if r['family'] in ['plane','dbc']:command+=['--planar']
        if r['family']=='dbc':command+=['--double-branched-cover']
        if r['passes']:command+=['--pass-moves']
        if r['profile']=='isolated':command+=['--no-3D-reduction','--nb-moves-III=0']
        command+=[cases[r['case']]['path']];start=time.perf_counter()
        try:job=subprocess.run(command,capture_output=True,text=True,timeout=10)
        except subprocess.TimeoutExpired:return dict(command=command,status='wall_timeout',seconds=time.perf_counter()-start)
        result=dict(command=command,seconds=time.perf_counter()-start)
        if job.returncode:result.update(status='error',detail=job.stderr[-3000:])
        elif 'Polynomial: TIMEOUT' in job.stdout:
            result.update(status='resource_limit' if 'budget exceeded' in job.stderr else 'timeout',detail=job.stderr[-3000:])
        elif 'Polynomial:' in job.stdout:result.update(status='ok',polynomial=job.stdout.split('Polynomial:',1)[1].strip())
        else:raise RuntimeError((command,job.stdout,job.stderr))
        if result['status']=='error':raise RuntimeError(result)
        return result
    for original in reference['results']:
        if original['case'] not in a.cases or original['passes']:continue
        r={k:original[k] for k in ['case','family','passes','profile']};r['variants']={};data['results'].append(r)
        methods=['frontier','recursive-simplify'];order=methods if len(data['results'])%2 else methods[::-1]
        for method in order:r['variants'][method]=dict(warmup=run(r,method),samples=[])
        for round_index in range(3):
            for method in order if round_index%2==0 else order[::-1]:
                v=r['variants'][method]
                if v['warmup']['status']=='ok':v['samples'].append(run(r,method))
        values={s['polynomial'] for v in r['variants'].values() for s in [v['warmup']]+v['samples'] if s['status']=='ok'}
        values.update(v['warmup']['polynomial'].strip() for v in original['variants'].values() if 'polynomial' in v['warmup'])
        if len(values)>1:raise RuntimeError(f'CLI polynomial mismatch: {r}')
        for v in r['variants'].values():
            v['status']='ok' if v['samples'] and all(s['status']=='ok' for s in v['samples']) else v['warmup']['status'] if not v['samples'] else 'unstable'
            if v['status']=='ok':v['median_seconds']=statistics.median(s['seconds'] for s in v['samples'])
        if all('median_seconds' in v for v in r['variants'].values()):
            r['recursive_speedup']=r['variants']['frontier']['median_seconds']/r['variants']['recursive-simplify']['median_seconds']
        a.output.write_text(json.dumps(data,indent=2)+'\n');print(r['case'],r['family'],[(m,v['status']) for m,v in r['variants'].items()],r.get('recursive_speedup'),flush=True)

if __name__=='__main__':main()
