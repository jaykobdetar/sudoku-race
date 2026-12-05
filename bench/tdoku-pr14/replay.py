"""Replay the released solo, exact Tdoku PR and stock fastdoku PGO comparison."""
import argparse
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent

def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('data', 'meter', 'tdoku_library', 'sudoku', 'fastdoku', 'output'):
        parser.add_argument(arg, type=Path)
    parser.add_argument('--cpu', type=int, required=True)
    opts = parser.parse_args()
    os.sched_setaffinity(0, {opts.cpu})
    opts.output.mkdir(parents=True, exist_ok=True)
    log = opts.output / 'timings.jsonl'
    pins = json.loads((HERE / 'checks.json').read_text())
    corpora = json.loads((HERE.parent / 'corpora.json').read_text())['members']
    labels = {}
    for name, expected in pins.items():
        data = opts.data / name
        if digest(data) != corpora[data.stem]['sha256']:
            raise ValueError(f'Corpus differs from the recorded input: {data}')
        target = opts.output / (name + '.labels')
        if not target.exists():
            with data.open('rb') as src, target.open('xb') as dest:
                subprocess.run([opts.sudoku.resolve(), '--check'], stdin=src, stdout=dest, check=True)
        if digest(target) != expected['labels_sha256']:
            raise ValueError(f'Classification stream differs: {target}')
        labels[name] = target
    arms = ['release', 'tdoku', 'fastdoku']
    names = sorted(pins)
    with log.open('x', buffering=1) as stream:
        for lap in range(3):
            rotated = names[3*lap:] + names[:3*lap]
            for i, name in enumerate(rotated):
                data = opts.data / name
                pin = pins[name]
                offset = (lap + i) % len(arms)
                ordered = arms[offset:] + arms[:offset]
                for arm in (ordered[::-1] if lap == 1 else ordered):
                    if arm == 'fastdoku':
                        cmd = [opts.fastdoku.resolve(), 'bench', data, '--rounds', '3', '--threads', '1', '--engine', 'auto']
                        out = subprocess.check_output(cmd, text=True).strip()
                        m = re.fullmatch(r'\S+\s+(\d+(?:\.\d+)?) (ns|us)\s+\S+\s+\[(\d+) puzzles, (\d+) ok, auto, 1t, best/3, sum ([0-9a-f]+)\]', out)
                        if not m:
                            raise ValueError(out)
                        value, unit, n, solved, checksum = m.groups()
                        if (int(n), int(solved), int(checksum, 16)) != (pin['grids'], pin['sat'], int(pin['fast_hash'], 16)):
                            raise ValueError(f'fastdoku verification failed on {name}')
                        ns = float(value) * (1000 if unit == 'us' else 1)
                    else:
                        engine = 'release' if arm == 'release' else opts.tdoku_library.resolve()
                        cmd = [opts.meter.resolve(), engine, data, labels[name], 'time']
                        result = json.loads(subprocess.check_output(cmd, text=True))
                        if any(result[k] != pin[k] for k in ('grids', 'sat', 'unique', 'unique_hash')):
                            raise ValueError(f'{arm} verification failed on {name}')
                        ns = result['ns']
                    print(json.dumps(dict(lap=lap + 1, case=name, arm=arm, ns=ns, grids=pin['grids'])), file=stream)
if __name__ == '__main__':
    main()
