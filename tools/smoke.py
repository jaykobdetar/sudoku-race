"""Check first-solution validity, UNSAT, order, and malformed input."""
import subprocess
import sys
from pathlib import Path

PUZZLE = "530070000600195000098000060800060003400803001700020006060000280000419005000080079"
CONTRADICTION = "5" + PUZZLE[0] + PUZZLE[2:]
DIGITS = set("123456789")
HOUSES = ([[r * 9 + c for c in range(9)] for r in range(9)] +
          [[r * 9 + c for r in range(9)] for c in range(9)] +
          [[(3 * br + r) * 9 + 3 * bc + c for r in range(3) for c in range(3)]
           for br in range(3) for bc in range(3)])

def valid(puzzle, answer):
    return (len(answer) == 81 and
            all(g in "0." or g == a for g, a in zip(puzzle, answer)) and
            all(set(answer[i] for i in house) == DIGITS for house in HOUSES))

if __name__ == "__main__":
    exe = str(Path(sys.argv[1]).resolve())
    # A mixed partial block checks order and the final flush in every entry mode.
    puzzles = ([PUZZLE, CONTRADICTION] * 65) + ["." * 81]
    data = "\r\n".join(puzzles) + "\r\n\r\n"
    for flags in ([], ["--flush"], ["--bulk"], ["--mode", "challenger"]):
        result = subprocess.run([exe, *flags], input=data, text=True, capture_output=True, timeout=10, check=True)
        answers = result.stdout.splitlines()
        assert len(answers) == len(puzzles), flags
        for p, a in zip(puzzles, answers):
            assert (a == "UNSAT" if p == CONTRADICTION else valid(p, a)), (flags, p, a)
        bad = subprocess.run([exe, *flags], input=PUZZLE + "\ninvalid\n", text=True, capture_output=True, timeout=10)
        assert bad.returncode == 2 and valid(PUZZLE, bad.stdout.strip()), (flags, bad)
    print("Passed default, flush, bulk, and solo; 524 checked answers plus malformed input tests.")
