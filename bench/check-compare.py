import collections, hashlib, json, os, re, subprocess, time, sys
from pathlib import Path
data_arg, work_arg, fast_arg, cpu = sys.argv[1:]
root=Path(work_arg).resolve()
outputs=root/'checks'; outputs.mkdir(exist_ok=True)
prior=Path(data_arg).resolve()
fast=Path(fast_arg).resolve(); ours=root/'sudoku'; oracle=root/'exact-cover'
(root/'uniqueness-results.jsonl').write_text('')
inputs=sorted(prior.glob('puzzles[0-8]_*.txt')); assert len(inputs)==9
records=[]
for lap in range(3):
 for idx in range(9):
  f=inputs[(idx+lap)%9]
  stats={}
  dest={which:outputs/(which+'-'+f.stem+'.txt') for which in ('general','fastdoku')}
  commands={'general':[ours,'--check'],'fastdoku':[fast,'check',f]}
  for which in (('general','fastdoku') if (idx+lap)%2==0 else ('fastdoku','general')):
   with dest[which].open('wb') as out, f.open('rb') as inp:
    start=time.monotonic_ns()
    p=subprocess.run(['taskset','-c',cpu,*commands[which]],stdin=inp if which=='general' else subprocess.DEVNULL,stdout=out,stderr=subprocess.PIPE,check=True)
    stats[which]=(time.monotonic_ns()-start)/1e9
    p.stderr and print(p.stderr.decode(errors='replace'),flush=True)
  with dest['fastdoku'].open('rb') as a, dest['general'].open('rb') as b:
   expected_line=a.readline(); totals=collections.Counter()
   for j, got in enumerate(b,1):
    m=re.fullmatch(rb'line (\d+): (NO SOLUTION|MULTIPLE SOLUTIONS)\n',expected_line)
    if m and int(m[1])==j:
     expected=b'0\n' if m[2]==b'NO SOLUTION' else b'2+\n'; expected_line=a.readline()
    else: expected=b'1\n'
    if got!=expected: raise RuntimeError(f'{f} row {j}: {got!r} != {expected!r}')
    totals[got.strip().decode()]+=1
   summary=re.fullmatch(rb'(\d+) puzzles: (\d+) unique, (\d+) multiple, (\d+) unsolvable\n',expected_line)
   if not summary or a.readline() or tuple(map(int,summary.groups()))!=(j,totals['1'],totals['2+'],totals['0']):
    raise RuntimeError((f,expected_line,totals,j))
  if lap==0:
   # Evenly spaced deterministic sample, checked independently on a separately built DLX oracle.
   sample=outputs/(f.stem+'-dlx-sample.txt'); want=[]
   with f.open('rb') as boards,dest['general'].open('rb') as observed,sample.open('wb') as out:
    for i,(board,result) in enumerate(zip(boards,observed,strict=True)):
     if (i*min(512,j))//j != ((i-1)*min(512,j))//j:
      out.write(board);want.append(result)
   truth=subprocess.check_output(['taskset','-c',cpu,oracle,sample]).splitlines(keepends=True)
   if truth!=want:raise RuntimeError(f'DLX mismatch at {f}')
   verified=len(want)
  else: verified=0
  record={'lap':lap+1,'corpus':f.stem,'boards':j,'statuses':dict(totals),'seconds':stats,'dlx_verified':verified}
  with (root/'uniqueness-results.jsonl').open('a') as stream: stream.write(json.dumps(record)+'\n')
  print(json.dumps(record),flush=True)
