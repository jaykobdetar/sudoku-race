"""Summarize paired native timings with the declared control for each format."""
import csv,statistics as st,sys
from collections import defaultdict
pairs=[('gcc-pgo','gcc-control'),('rust-pgo','baseline'),('both-pgo','gcc-control'),('lto','clang-control'),('bolt','baseline')]
cells={}
count={}
raw=list(csv.DictReader(open(sys.argv[1])))
expect=len({r['case'] for r in raw})*2*8*5*3
assert len(raw)==expect==2400
for r in raw:
 k=(r['mode'],r['case'],r['arm'],int(r['lap']),int(r['round']))
 assert k not in cells
 n=int(r['boards']);count.setdefault(r['case'],n);assert count[r['case']]==n
 cells[k]=(int(r['cpu_ns'])/int(r['repeats']),int(r['wall_ns'])/int(r['repeats']))
for mode in ('first','check'):
 print('\n'+mode)
 for arm,ref in pairs:
  for idx,title in enumerate(('CPU','wall')):
   totals={}
   d={}
   for key in [arm,ref]:
    totals[key]=sum(st.median(cells[mode,n,key,i,j][idx] for i in range(5) for j in range(3)) for n in count)
   for n in count:
    a=st.median(cells[mode,n,arm,i,j][idx] for i in range(5) for j in range(3))
    b=st.median(cells[mode,n,ref,i,j][idx] for i in range(5) for j in range(3))
    d[n]=100*(1-a/b)
   effects=[]
   for i in range(5):
    x,y=[sum(st.median(cells[mode,n,k,i,j][idx] for j in range(3)) for n in count) for k in (arm,ref)]
    effects.append(100*(1-x/y))
   print(f'{arm} vs {ref} {title}: {totals[ref]/1e6:.3f}->{totals[arm]/1e6:.3f} ms '
         f'({100*(1-totals[arm]/totals[ref]):+.2f}% time saved), '
         f'{sum(v>0 for v in d.values())}/{len(d)} faster sets; '
         f'paired lap range {min(effects):+.2f}% to {max(effects):+.2f}%')
