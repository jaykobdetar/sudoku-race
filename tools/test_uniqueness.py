import random, sys, subprocess
from pathlib import Path
ALL=(1<<9)-1
def count(p):
    a=[0]*9; b=[0]*9; c=[0]*9; g=list(p); blanks=[]
    for pos,k in enumerate(g):
        r,s=divmod(pos,9); t=r//3*3+s//3
        if k=='.': blanks.append((r,s,t)); continue
        u=1<<(int(k)-1)
        if u & (a[r]|b[s]|c[t]): return 0
        a[r]|=u;b[s]|=u;c[t]|=u
    def dfs(i,limit):
        if i==len(blanks):return 1
        best=10
        for j in range(i,len(blanks)):
            r,s,t=blanks[j]
            m=ALL^ (a[r]|b[s]|c[t]); n=m.bit_count()
            if n<best: best=n; pick=j; opts=m
            if not best:return 0
        blanks[i],blanks[pick]=blanks[pick],blanks[i]
        r,s,t=blanks[i]; found=0
        while opts and found<limit:
            u=opts&-opts;opts^=u
            a[r]^=u;b[s]^=u;c[t]^=u
            found+=dfs(i+1,limit-found)
            a[r]^=u;b[s]^=u;c[t]^=u
        blanks[i],blanks[pick]=blanks[pick],blanks[i]
        return found
    return dfs(0,2)
rng=random.Random(202612050731)
boards=['.'*81,'11'+'.'*79]
base=''.join(str((r*3+r//3+c)%9+1) for r in range(9) for c in range(9))
for i in range(180):
    perm=rng.sample('123456789',9)
    row=sum([rng.sample(range(k,k+3),3) for k in rng.sample([0,3,6],3)],[])
    col=sum([rng.sample(range(k,k+3),3) for k in rng.sample([0,3,6],3)],[])
    g=[perm[int(base[9*r+c])-1] for r in row for c in col]
    for j in rng.sample(range(81),rng.choice([0,1,12,24,40,46,50,55])):g[j]='.'
    boards.append(''.join(g))
    k=rng.randrange(81);r,s=divmod(k,9)
    taken=set(g[9*r:9*r+9]+g[s::9]+[g[9*x+y] for x in range(r//3*3,r//3*3+3) for y in range(s//3*3,s//3*3+3)])
    free=sorted(set('123456789')-taken)
    if free:
        g[k]=rng.choice(free);boards.append(''.join(g))
labels=[count(g) for g in boards]
assert set(labels)=={0,1,2}
expected=b"".join((b"0\n",b"1\n",b"2+\n")[v] for v in labels)
exe=str(Path(sys.argv[1] if len(sys.argv)>1 else "./sudoku").resolve())
def invoke(payload,*options):
    return subprocess.run([exe,"--check",*options],input=payload,capture_output=True,timeout=60)
data=("\n".join(boards)+"\n").encode()
result=invoke(data)
assert result.returncode==0 and result.stdout==expected and not result.stderr, result
# CRLF, empty line, both blank encodings, malformed record, continue to the next record.
r=invoke(b"\r\n"+(b"0"*81)+b"\r\ninvalid\n"+boards[1].encode()+b"\n","--flush")
assert r.returncode==2 and r.stdout==b"2+\nINVALID\n0\n",r
r=invoke(b"","--unknown")
assert r.returncode==2 and b"Usage:" in r.stderr,r
print(f"{len(boards)} independent capped counts matched; invalid input and pipe protocol passed")
