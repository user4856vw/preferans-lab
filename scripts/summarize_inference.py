#!/usr/bin/env python3
"""Paired latency summaries; no claims about physical Android performance."""
import csv, sys, statistics, math
from collections import defaultdict
rows=list(csv.DictReader(open(sys.argv[1])))
assert rows and len(rows)%30==0
groups=defaultdict(list)
for r in rows:
    groups[int(r["trick"])].append(r)
    groups[0].append(r)
def quantile(v,p):
    return sorted(v)[max(0,math.ceil(p*len(v))-1)]
for t in range(11):
    allrows=groups[t]
    if not allrows:continue
    a=[r for r in allrows if r["forced"]=="0"]
    print(f"trick={t or 'all'} positions={len(allrows)} decisions={len(a)}")
    if not a:continue
    f=[int(r["full"]) for r in a];l=[int(r["follow"]) for r in a];raw=[int(r["raw"]) for r in a]
    print(f"  mean worlds raw/follow/full={statistics.mean(raw):.3f}/{statistics.mean(l):.3f}/{statistics.mean(f):.3f}; additional trump pruning={sum(x<y for x,y in zip(f,l))}/{len(a)}")
    for n in (8,32,128):
        print(f"  budget {n}: exact eligible {sum(x<=n for x in f)}/{len(a)} ({100*sum(x<=n for x in f)/len(a):.2f}%)")
    if not int(a[0]["budget"]):continue
    for label,b in (("all",a),("exact",[r for r in a if r["exact"]=="1"]),("fallback",[r for r in a if r["exact"]=="0"])):
        if not b:continue
        x=[float(r["fixed_ms"]) for r in b];y=[float(r["hybrid_ms"]) for r in b]
        u=sum(float(r["fixed_cpu_ms"]) for r in b);v=sum(float(r["hybrid_cpu_ms"]) for r in b)
        solves=[sum(int(r[k]) for r in b) for k in ("fixed_solves","hybrid_solves")]
        changes=sum(r["fixed_card"]!=r["hybrid_card"] for r in b)
        fmt=lambda z:"/".join(f"{quantile(z,p):.3f}" for p in (.5,.95,.99))
        print(f"  {label} n={len(b)} fixed/hybrid p50/p95/p99 ms={fmt(x)} vs {fmt(y)}; total ms {sum(x):.3f}/{sum(y):.3f}; CPU ms {u:.3f}/{v:.3f}; native solves {solves}; recommendation changes {changes}/{len(b)}")
    if t==0:
        games=defaultdict(lambda:[0.,0.])
        for r in a:
            games[r["deal"]][0]+=float(r["fixed_cpu_ms"])
            games[r["deal"]][1]+=float(r["hybrid_cpu_ms"])
        # Per-game solver CPU only; not full UI or battery draw.
        delta=[y-x for x,y in games.values()]
        se=statistics.stdev(delta)/math.sqrt(len(delta)) if len(delta)>1 else float("nan")
        print(f"  mean paired solver CPU delta per deal {statistics.mean(delta):.3f} ms, deal-cluster SE {se:.3f} ms")
