#!/usr/bin/env python3
"""Run an explicitly chosen selected implementation using exactly eight MPI ranks."""
from pathlib import Path
import argparse,json,os,shutil,subprocess
from build import ROOT,manifest

def main():
    """Use original driver selectors and preserve the canonical seed/timing setup."""
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--method',choices=list(manifest()['methods']),required=True)
    parser.add_argument('--scale',type=int,choices=[1000,10000,100000,1000000],default=1000)
    parser.add_argument('--binary',type=Path)
    parser.add_argument('--seed',type=int,choices=range(20260616,20260626),help='Explicit historical matched-seed replication; default is the canonical seed.')
    args=parser.parse_args()
    binary=(args.binary or ROOT/'build'/f'{args.method}_t{args.scale}').resolve()
    if not binary.is_file():raise SystemExit('Build the selected method first with tools/build.py.')
    # Prevent accidentally running a different method or compile-time task scale.
    metadata=binary.with_name(binary.name+'.build.json')
    if not metadata.is_file():
        raise SystemExit('Missing build metadata; build this binary with tools/build.py --output.')
    record=json.loads(metadata.read_text())
    if record.get('method')!=args.method or record.get('scale')!=args.scale:
        raise SystemExit('Binary method/scale does not match the requested run; rebuild the selected target.')
    matrix='datamatrix_1000000_compact' if args.scale==1000000 else f'datamatrix_{args.scale}'
    for filename in (matrix,'Power_Consumption.txt'):
        if not (ROOT/'data'/filename).is_file():
            raise SystemExit(f'Missing data/{filename}; run zsh tools/download_datasets.sh first.')
    launcher=os.environ.get('MPIRUN') or shutil.which('mpirun')
    if not launcher:raise SystemExit('MPI launcher not found; set MPIRUN.')
    # Do not inherit stale algorithm/seed overrides from another experiment.
    env={k:v for k,v in os.environ.items() if not k.startswith('CED_')}
    env.update(manifest()['methods'][args.method]['environment'])
    arguments=[]
    if args.seed is not None:
        if args.method=='MetaDE':arguments=['--seed',str(args.seed)]
        else:env['CED_SEED']=str(args.seed)
    subprocess.run([launcher,'-np','8',str(binary),*arguments],cwd=ROOT,env=env,check=True)
if __name__=='__main__':main()
