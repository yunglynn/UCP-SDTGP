#!/usr/bin/env python3
"""Verify packaged source bytes/links and optionally rebuild all 52 configurations."""
from pathlib import Path
import argparse,hashlib,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-all',action='store_true')
    args=parser.parse_args()
    entries=json.loads((ROOT/'release_checksums.json').read_text())
    for rel,entry in entries.items():
        path=ROOT/rel
        if entry['type']=='symlink':
            assert path.is_symlink() and str(path.readlink())==entry['target'],rel
        assert hashlib.sha256(path.read_bytes()).hexdigest()==entry['sha256'],rel
    print('Verified',len(entries),'packaged files and symbolic links.')
    if args.build_all:
        methods=json.loads((ROOT/'manifest.json').read_text())['methods']
        for method in methods:
            for scale in (1000,10000,100000,1000000):
                subprocess.run([sys.executable,str(ROOT/'tools/build.py'),'--method',method,'--scale',str(scale)],check=True)
        print('All 52 configurations built.')
if __name__=='__main__':main()
