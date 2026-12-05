#!/usr/bin/env python3
"""Paired process-level benchmark; no corpus rows or profiles are redistributed."""
import argparse
import json
import os
import random
import statistics
import subprocess
import tempfile
import time
from pathlib import Path

DIGITS=set(b'123456789')
HOUSES=tuple([tuple(range(i*9, (i+1)*9)) for i in range(9)] +
             [tuple(range(i,81,9)) for i in range(9)] +
             [tuple(a+9*r+c for r in range(3) for c in range(3)) for a in range(0,81,27) for a in (a,a+3,a+6)])
MODES={'first':['--mode','challenger'],'check':['--check']}
CAPPED={b'0':b'0', b'1':b'1', b'2':b'2+'}

def verify(mode, inputs, counts, reads):
    for puzzle, expected, actual in zip(inputs, counts, reads, strict=True):
        if mode=='check':
            if actual != CAPPED[expected]: raise ValueError(f'count mismatch: expected {expected!r}, got {actual!r} for {puzzle!r}')
        elif expected==b'0':
            if actual!=b'UNSAT':raise ValueError('false solution')
        elif len(actual)!=81 or any(a!=b and a!=46 for a,b in zip(puzzle,actual,strict=True)) or any({actual[i] for i in h}!=DIGITS for h in HOUSES):
            raise ValueError('invalid witness')

def main():
    pa=argparse.ArgumentParser()
    pa.add_argument('--work',type=Path,required=True,help='Scratch directory that contains data/ and will hold temporary test inputs')
    pa.add_argument('--input',choices=['validation','holdout'],default='holdout')
    pa.add_argument('--mode',choices=[*MODES,'all'],default='all')
    pa.add_argument('--cpu',type=int,default=2)
    pa.add_argument('--laps',type=int,default=9)
    pa.add_argument('--reserve',action='store_true',help='also run the separate 313-grid synthetic reserve')
    pa.add_argument('--repeat-min',type=int,default=60000)
    pa.add_argument('--log',type=Path,required=True)
    pa.add_argument('arms',nargs='+',help='label=/absolute/path/to/sudoku, first arm is control')
    a=pa.parse_args()
    arms={name:str(Path(path).resolve(strict=True)) for name,path in (x.split('=',1) for x in a.arms)}
    if len(arms)<2 or len(arms)!=len(a.arms) or a.laps<3:pa.error('need distinct arms and at least 3 laps')
    work=a.work.resolve(strict=True)
    os.sched_setaffinity(0,{a.cpu})
    suites=[]
    modes=list(MODES) if a.mode=='all' else [a.mode]
    shutil_out = work/'expanded'
    shutil_out.mkdir(exist_ok=True)
    paths=sorted((work/'data').glob(f'{a.input}-*.txt'))
    assert len(paths)==9
    if a.reserve: paths.append(work/'data'/'synthetic-reserve.txt')
    for p in paths:
        clear=p.read_bytes(); rows=clear.splitlines(); counts=p.with_suffix('.truth').read_bytes().splitlines()
        assert len(rows)==len(counts) and rows
        repeat=(a.repeat_min+len(rows)-1)//len(rows); expanded=shutil_out/p.name
        with expanded.open('wb') as fd:
            for _ in range(repeat):fd.write(clear)
        suites.append((p,expanded,rows,counts,repeat))
    results={}
    with tempfile.TemporaryDirectory(dir=work) as td,a.log.open('x') as log:
        probe=Path(td)/'probe.out'
        for p,expand,rows,counts,repeat in suites:
            for mode in modes:
                ref=None
                for label,exe in arms.items():
                    with p.open('rb') as fd,probe.open('wb') as out:
                        subprocess.run([exe,*MODES[mode]],stdin=fd,stdout=out,check=True,timeout=120)
                    raw=probe.read_bytes()
                    verify(mode,rows,counts,raw.splitlines())
                    if ref is None:ref=raw
                    elif ref!=raw:
                        # Different witnesses on multi-solution inputs are legal, but unexpected for compiler changes.
                        raise ValueError(f'output bytes diverged: {label} {mode} {p.name}; valid witness')
        for lap in range(a.laps):
            rng=random.Random(711+lap)
            cases=[(p,ex,rows,repeat,mode) for p,ex,rows,_,repeat in suites for mode in modes];rng.shuffle(cases)
            for i,(p,ex,rows,repeat,mode) in enumerate(cases):
                order=list(arms); rng.shuffle(order)
                if lap%2: order.reverse()
                for label in order:
                    with ex.open('rb') as fd, open(os.devnull,'wb') as out:
                        t=time.monotonic_ns()
                        # Timed waitpid must block. CPython's timeout polling can add tens of ms.
                        # For a hard deadline, wrap the entire benchmark in an external watchdog.
                        subprocess.run([arms[label],*MODES[mode]],stdin=fd,stdout=out,check=True)
                        dt=time.monotonic_ns()-t
                    key=(p.stem,mode,label);results.setdefault(key,[]).append(dt/len(rows)/repeat)
                    print(json.dumps(dict(lap=lap+1,dataset=p.stem,mode=mode,arm=label,unique_rows=len(rows),repeats=repeat,ns=dt)),file=log,flush=True)
    labels=list(arms)
    print('| Set | Mode | '+' | '.join(labels)+' |')
    print('|---|---|'+'---:|'*len(arms))
    for p,_,rows,_,_ in suites:
        for mode in modes:
            print('| '+p.stem+' | '+mode+' | '+' | '.join(f'{statistics.median(results[p.stem,mode,label])/1000:.3f} µs' for label in labels)+' |')
    for mode in modes:
        totals={label:sum(len(rows)*statistics.median(results[p.stem,mode,label]) for p,_,rows,_,_ in suites) for label in labels}
        print(mode,', '.join(f'{label}: {totals[label]/1e6:.2f} ms, {100*(1-totals[label]/totals[labels[0]]):+.2f}% time savings' for label in labels))
if __name__=='__main__':main()
