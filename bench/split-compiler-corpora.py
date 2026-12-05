#!/usr/bin/env python3
"""Prepare a deterministic train/validation/holdout split from the full normalized Tdoku corpus."""
import argparse
import hashlib
import json
import random
import re
import subprocess
from pathlib import Path

def main():
    pa=argparse.ArgumentParser(description=__doc__)
    pa.add_argument('normalized',type=Path,help='Nine grid files from the pinned corpus; see corpora.json')
    pa.add_argument('oracle',type=Path,help='Independent count-to-two oracle; see compiler-experiments guide')
    pa.add_argument('work',type=Path,help='New scratch directory')
    args=pa.parse_args()
    inventory=json.loads(Path(__file__).with_name('corpora.json').read_text())['members']
    args.work.mkdir(parents=True,exist_ok=False)
    out=args.work/'data';out.mkdir()
    arms=('train','validation','holdout')
    all_train={}
    manifest={}
    for path in sorted(args.normalized.glob('puzzles[0-8]_*.txt')):
        it=inventory[path.stem]
        with path.open('rb') as stream:
            if hashlib.file_digest(stream,'sha256').hexdigest()!=it['sha256']:raise ValueError(path)
        indices=set(random.Random(636282+int(path.name[7])).sample(range(it['records']),min(18000,it['records'])))
        target={name:{} for name in arms}
        with path.open('rb') as stream:
            for i,line in enumerate(stream):
                if i not in indices: continue
                puzzle=line.strip().replace(b'0',b'.')
                if not re.fullmatch(rb'[.1-9]{81}',puzzle):raise ValueError(path)
                rank=int.from_bytes(hashlib.blake2s(puzzle,digest_size=8,person=b'sudopgo').digest(),'big')%10
                label=arms[0 if rank<5 else 1 if rank<7 else 2]
                target[label].setdefault(puzzle,None)
        assert i+1==it['records']
        for label in arms:
            group=target[label]
            p=out/f'{label}-{path.name}'
            p.write_bytes(b''.join(row+b'\n' for row in group))
            row=dict(boards=len(group),sha256=hashlib.sha256(p.read_bytes()).hexdigest())
            if label!='train':
                raw=subprocess.check_output([args.oracle.resolve(strict=True),p],timeout=300).splitlines()
                if len(raw)!=len(group) or any(x not in (b'0',b'1',b'2+') for x in raw):raise ValueError('Oracle output mismatch')
                p.with_suffix('.truth').write_bytes(b''.join(x[:1]+b'\n' for x in raw))
                row['counts']={str(i):raw.count(code) for i,code in enumerate((b'0',b'1',b'2+'))}
            else:
                all_train.update(group)
            manifest[p.name]=row
    if len(manifest)!=27:raise ValueError('Expected all nine corpus families')
    train=list(all_train)
    random.Random(90210).shuffle(train)
    p=out/'training-mix.txt';p.write_bytes(b''.join(row+b'\n' for row in train))
    manifest[p.name]=dict(boards=len(train),sha256=hashlib.sha256(p.read_bytes()).hexdigest())
    (out/'MANIFEST.json').write_text(json.dumps(manifest,indent=2)+'\n')

if __name__=='__main__':main()
