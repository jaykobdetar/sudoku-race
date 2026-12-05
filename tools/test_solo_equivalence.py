"""Compare poll-free release outputs with a matched poll-enabled control."""
from pathlib import Path
import subprocess
import sys

release,control=(str(Path(x).resolve(strict=True)) for x in sys.argv[1:3])
rows=Path(sys.argv[3]).read_text().splitlines()
stream='\n'.join(row.split('\t')[-1] for row in rows).encode()+b'\n'
for opts in (['--mode','challenger'],['--check'],['--bulk'],['--mode','both'],['--mode','first'],[]):
    outputs=[subprocess.check_output([e,*opts],input=stream,timeout=120) for e in (release,control)]
    if (opts and opts[0] in ('--check','--bulk')) or opts==['--mode','challenger']:
        assert outputs[0]==outputs[1],opts
    else:
        # Different race winners can select distinct witnesses. Compare satisfiability
        # and verify every first solution against all givens and constraints.
        expected=[r.split('\t')[-2]=='1' for r in rows]
        houses=[[i*9+j for j in range(9)] for i in range(9)]+[[i+9*j for j in range(9)] for i in range(9)]
        houses+=[[r*9+c+9*i+j for i in range(3) for j in range(3)] for r in (0,3,6) for c in (0,3,6)]
        for output in outputs:
            for solution,puzzle,sat in zip(output.splitlines(),stream.splitlines(),expected,strict=True):
                if not sat: assert solution==b'UNSAT',(opts,puzzle)
                else:
                    assert len(solution)==81 and all(g in b'0.' or solution[i]==g for i,g in enumerate(puzzle))
                    assert all({solution[i] for i in cell}==set(b'123456789') for cell in houses)
    print(f'{len(rows)} verified rows: {" ".join(opts) or "default race"}')
