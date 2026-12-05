"""Check the two Challenger objects' exported ABI and cancellation dependency."""
from pathlib import Path
import subprocess
import sys

root=Path(sys.argv[1])
def find(glob):
    items=list(root.glob(glob))
    if len(items)!=1:raise ValueError(f'Expected one {glob} in the clean build; got {len(items)}')
    return items[0]
def symbols(obj,*flags):
    raw=subprocess.check_output(['nm',*flags,obj],text=True)
    return {row.split()[-1] for row in raw.splitlines() if row.strip()}
solo=find('solo-challenger-*.isolated.o')
race=find('challenger-*.isolated.o')
assert symbols(solo,'-g','--defined-only')=={'solve_challenger_solo','count_challenger_solo'}
assert symbols(race,'-g','--defined-only')=={'race_challenger','count_challenger'}
assert 'sudoku_race_poll' not in symbols(solo,'-u')
assert 'sudoku_race_poll' in symbols(race,'-u')
print('Solo Challenger has no poll dependency; racing Challenger retains it.')
