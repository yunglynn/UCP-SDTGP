#!/usr/bin/env python3
"""Run an explicitly chosen selected implementation using exactly eight MPI ranks."""
from pathlib import Path
import argparse,os,shutil,subprocess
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
