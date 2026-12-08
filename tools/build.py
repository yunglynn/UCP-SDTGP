#!/usr/bin/env python3
"""Build only the selected thirteen implementations with their frozen flags."""
from pathlib import Path
import argparse,json,os,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1]
def manifest():
    """Read the version/translation-unit manifest shipped with this source tree."""
    return json.loads((ROOT/'manifest.json').read_text())
def command(method,scale,output,compiler=None,root=ROOT):
    """Resolve original units and flags; scale is the only numerical build choice."""
    entry=manifest()['methods'][method]
    cc=compiler or os.environ.get('MPICXX') or shutil.which('mpic++')
    if not cc:raise SystemExit('MPI C++ compiler not found; set MPICXX.')
    return [cc,*entry['flags'],f'-DTNUM={scale}',*['-I'+str(root/x) for x in entry['include']],*[str(root/x) for x in entry['units']],'-o',str(output)]
def main():
    """Compile to fresh binary paths; never execute a scheduling experiment."""
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--method',choices=list(manifest()['methods']),required=True)
    parser.add_argument('--scale',type=int,choices=[1000,10000,100000,1000000],default=1000)
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    output=(args.output or ROOT/'build'/f'{args.method}_t{args.scale}').resolve()
    output.parent.mkdir(parents=True,exist_ok=True)
    cmd=command(args.method,args.scale,output)
    subprocess.run(cmd,cwd=ROOT,check=True)
    (output.parent/(output.name+'.build.json')).write_text(json.dumps({'method':args.method,'scale':args.scale,'command':cmd},indent=2)+'\n')
    print(output)
if __name__=='__main__':main()
