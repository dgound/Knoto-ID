#!/usr/bin/env python3
"""Check evaluator workload as well as selected diagrams on completed timing cases.

DBC's diagnostic API exposes recursive rather than frontier counters, so DBC
uses the separate polynomial/classification and budget checks instead.
"""
import argparse,json,subprocess
from pathlib import Path
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('before',type=Path)
parser.add_argument('after',type=Path)
parser.add_argument('measurements',type=Path)
parser.add_argument('output',type=Path)
args=parser.parse_args();root=Path(__file__).resolve().parent
rows=[]
for case in json.loads(args.measurements.read_text())['polynomial']:
    if case['family']=='dbc' or any(case[v]['status']!='ok' for v in ('before','after')):continue
    row={k:case[k] for k in ('input','family','profile')}
    for version in ('before','after'):
        binary=getattr(args,version).resolve()/'tests/pass_runtime_benchmark'
        p=subprocess.run([str(binary),str(root/case['input']),case['family'],'1',case['profile'],'frontier','10','1','--stats'],
                         capture_output=True,text=True,check=True,timeout=15)
        lines=[line.split('\t') for line in p.stdout.splitlines() if line.startswith('stats\t')]
        assert len(lines)==1 and lines[0][1]=='ok',p.stdout+p.stderr
        row[version]=dict(zip(('peak_states','max_boundary','transitions'),map(int,lines[0][2:])))
    assert row['before']==row['after'],row
    rows.append(row)
    args.output.write_text(json.dumps(rows,indent=2)+'\n')
print(len(rows),'frontier workloads matched')
