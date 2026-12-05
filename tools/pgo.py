"""Train and build a GCC+Rust PGO variant from an explicit training corpus."""
from pathlib import Path
import argparse
import os
import shutil
import subprocess
import sys

TOP=Path(__file__).resolve().parents[1]


def call(args, **kwargs):
    subprocess.run([str(x) for x in args],check=True,**kwargs)


def train_profiles(train, training, prof, tool):
    env=dict(os.environ,LLVM_PROFILE_FILE=str(prof/'rust-raw'/'%m-%p.profraw'))
    modes=[['--mode',mode] for mode in ['challenger','old','scalar','tdoku','auto','both']]
    modes += [['--check'], ['--bulk']]
    for mode in modes:
        with training.open('rb') as inp:
            call([train,*mode],stdin=inp,stdout=subprocess.DEVNULL,env=env)
    raw=sorted(p for p in (prof/'rust-raw').glob('*.profraw') if p.stat().st_size)
    gcc=sorted(p for p in (prof/'gcc').rglob('*.gcda') if p.stat().st_size)
    if not raw or not gcc:raise RuntimeError('Both compilers must produce nonempty profiles')
    print(f'Training profiles: {len(gcc)} GCC files, {len(raw)} Rust files',flush=True)
    call([tool,'merge','-o',prof/'rust.profdata',*raw])

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('training',type=Path,help='81-character grids, one per line; keep independent of evaluation')
    cli.add_argument('--llvm-profdata',default=os.environ.get('LLVM_PROFDATA','llvm-profdata'))
    cli.add_argument('--work',type=Path,required=True,help='New scratch directory (must not exist)')
    cli.add_argument('--output',type=Path,required=True,help='Output path for the optimized solver')
    args=cli.parse_args()
    if not args.training.is_file() or not args.training.stat().st_size:
        cli.error('Supply a nonempty training file')
    tool=shutil.which(args.llvm_profdata)
    if not tool:cli.error('Use --llvm-profdata with the LLVM version in rustc -vV')
    work=args.work.resolve()
    work.mkdir(parents=True,exist_ok=False)
    prof=work/'profile'
    train=work/'train-sudoku'
    base=[sys.executable,TOP/'tools/build.py','--integrated','--static-tables',
          '--static-cover','--fine','--work',work/'compile','--profile-dir',prof]
    call([*base,'--pgo','generate','--output',train])
    train_profiles(train, args.training, prof, tool)
    call([*base,'--pgo','use','--output',args.output.resolve()])


if __name__=='__main__':
    main()
