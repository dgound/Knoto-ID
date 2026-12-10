#!/usr/bin/env python3
"""Collect branch reductions separately from timed batches."""
import argparse,json,subprocess
from pathlib import Path

def main():
    p=argparse.ArgumentParser();p.add_argument('binary',type=Path);p.add_argument('output',type=Path);a=p.parse_args()
    rows=[]
    for name in ['curve-32-1','curve-32-2','curve-60-0']:
        for family in ['sphere','plane','dbc']:
            path=Path(__file__).parent/'pass_runtime_inputs'/(name+'.xyz')
            command=[str(a.binary.resolve()),str(path.resolve()),family,'0','default','recursive-simplify','5','1','--stats']
            r=subprocess.run(command,capture_output=True,text=True,timeout=10,check=True)
            line=next(line for line in r.stdout.splitlines() if line.startswith('recursive_stats\t'))
            fields=line.split('\t')
            row=dict(case=name,family=family,profile='default',passes=False,outcome=fields[1],
                     **dict(zip(['nodes','leaves','type_I','type_II','interior_type_I','interior_type_II'],map(int,fields[2:]))))
            rows.append(row);a.output.write_text(json.dumps(rows,indent=2)+'\n');print(row,flush=True)
if __name__=='__main__':main()
