#!/usr/bin/env python3
"""Report interleaved paired benchmark logs, including lap-bootstrap variation."""
import csv, json, random, statistics, sys
from collections import defaultdict
from pathlib import Path

path=Path(sys.argv[1])
if path.suffix=='.csv':
    with path.open(newline='') as f:
        records=list(csv.DictReader(f))
    for r in records:
        for key in ('lap','unique_rows','repeats','ns'):r[key]=int(r[key])
else:records=[json.loads(s) for s in path.read_text().splitlines()]
rows={}; samples={}; arm_order={}
for r in records:
    arm_order.setdefault(r['arm'],len(arm_order))
    k=r['dataset'],r['mode']
    assert rows.setdefault(k,r['unique_rows'])==r['unique_rows']
    cell=(*k,r['arm'],r['lap'])
    assert cell not in samples
    samples[cell]=r['ns']/r['repeats']
base=sys.argv[2]; laps=sorted({r['lap'] for r in records})
assert base in arm_order
for mode in sorted({r['mode'] for r in records}):
    cases=sorted(p for p,m in rows if m==mode)
    print('\n'+mode)
    for arm in arm_order:
        if arm==base:continue
        by_arm={j:sum(samples[p,mode,arm,j] for p in cases) for j in laps}
        by_base={j:sum(samples[p,mode,base,j] for p in cases) for j in laps}
        effects=[1-by_arm[j]/by_base[j] for j in laps]
        rng=random.Random(5169)
        rs=sorted(statistics.median(rng.choices(effects,k=len(effects))) for _ in range(6000))
        d={p:1-statistics.median(samples[p,mode,arm,j] for j in laps)/statistics.median(samples[p,mode,base,j] for j in laps) for p in cases}
        med_base=sum(statistics.median(samples[p,mode,base,j] for j in laps) for p in cases)
        med_arm=sum(statistics.median(samples[p,mode,arm,j] for j in laps) for p in cases)
        worst=min(d,key=d.get)
        print(f'{arm}: {med_arm/1e6:.2f} vs {med_base/1e6:.2f} ms summed corpus medians; '
              f'{100*(1-med_arm/med_base):+.2f}% time savings; median paired-lap delta {100*statistics.median(effects):+.2f}% '
              f'[lap-bootstrap {100*rs[150]:+.2f}%, {100*rs[5849]:+.2f}%]; '
              f'{sum(x>0 for x in d.values())}/{len(d)} datasets; worst {worst}: {100*d[worst]:+.2f}%')
