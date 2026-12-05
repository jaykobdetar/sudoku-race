from collections import defaultdict
from pathlib import Path
from statistics import median
import json, re, sys
root=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parent
first=defaultdict(dict)
counts=defaultdict(dict)
for s in (root/'native-timings.txt').read_text().splitlines():
 m=re.match(r'pass=(\d+) (ours|fastdoku) (puzzles[0-8][^ ]+\.txt)\s+([0-9.]+) (ns|us)(?:/board)? .*?\[(\d+) puzzles, (\d+) ok, .*?sum ([0-9a-f]+)\]',s)
 if not m:raise ValueError(s)
 l,a,n,v,u,b,k,x=m.groups(); first[n][int(l),a]=float(v)*(1000 if u=='us' else 1),int(b),int(k),x
for s in (root/'native-count-timings.txt').read_text().splitlines():
 if not s.startswith('pass='):continue
 m=re.match(r'pass=(\d+) (ours|fastdoku) (puzzles[0-8][^ ]+\.txt) ([0-9.]+) ns/board \[(\d+) puzzles, (\d+) zero, (\d+) unique, (\d+) multiple, .*?sum ([0-9a-f]+)\]',s)
 if not m:raise ValueError(s)
 l,a,n,v,b,*tail=m.groups();counts[n][int(l),a]=float(v),int(b),*tail
cli=defaultdict(list)
for row in (root/'uniqueness-results.jsonl').read_text().splitlines():
 p=json.loads(row); cli[p['corpus']+'.txt'].append(p)
assert set(first)==set(counts)==set(cli) and len(first)==9
wins=[0]*3;pairs=[0]*3
sums=[[0,0] for _ in range(3)]; checked=samples=0
print('| Corpus | Inputs | First solution: ours / fastdoku (µs) | Count to two: ours / fastdoku (µs) | CLI: ours / fastdoku (µs) | 0 / 1 / 2+ |')
print('|---|---:|---:|---:|---:|---:|')
for n in sorted(first):
 f,c,q=first[n],counts[n],sorted(cli[n],key=lambda p:p['lap'])
 assert len(f)==len(c)==6 and len(q)==3
 for i in range(1,4):
  assert f[i,'ours'][1:3]==f[i,'fastdoku'][1:3]
  if n[7] not in ('7','8'):assert f[i,'ours'][3]==f[i,'fastdoku'][3],n
  assert c[i,'ours'][1:]==c[i,'fastdoku'][1:],n
  assert c[i,'ours'][1]==f[i,'ours'][1]==q[i-1]['boards']
  assert tuple(map(int,c[i,'ours'][2:5]))==tuple(q[i-1]['statuses'].get(x,0) for x in ('0','1','2+'))
 b=f[1,'ours'][1]; checked+=b; samples+=sum(p['dlx_verified'] for p in q)
 v=[]
 for j, raw in enumerate([[ [f[i,a][0]/1000 for i in range(1,4)] for a in ('ours','fastdoku')],[ [c[i,a][0]/1000 for i in range(1,4)] for a in ('ours','fastdoku')],[ [p['seconds'][a]*1e6/b for p in q] for a in ('general','fastdoku')]]):
  x,y=map(median,raw); v.append(f'{x:.3f} / {y:.3f}')
  wins[j]+=x<y; pairs[j]+=sum(u<w for u,w in zip(*raw))
  sums[j][0]+=x*b/1e6;sums[j][1]+=y*b/1e6
 t=q[0]['statuses']; print(f'| {n.removesuffix(".txt")} | {b:,} | '+ ' | '.join(v)+ ' | '+ ' / '.join(f'{t.get(x,0):,}' for x in ('0','1','2+'))+' |')
print()
for i,label in enumerate(('first-solution','count-only','end-to-end check')):
 a,b=sums[i];print(f'{label}: {wins[i]}/9 corpus median wins; {pairs[i]}/27 paired wins; sum of corpus median times {a:.3f}s vs {b:.3f}s ({b/a:.3f}×).')
print(f'Coverage: {checked:,} inputs per full pass; {3*checked:,} row-by-row uniqueness pairs; {samples:,} exact-cover sample cases and 299 independent Python reserve boards.')
