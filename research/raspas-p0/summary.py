import csv, statistics as s, math, sys
from collections import defaultdict
groups=defaultdict(dict)
with open(sys.argv[1]) as f:
    for r in csv.DictReader(f):
        k=tuple(int(r[x]) for x in ('convention','cohort','opponent'))
        d,b=int(r['deal']),int(r['budget'])
        assert (d,b) not in groups[k]
        groups[k][d,b]=(int(r['own_tricks']),float(r['wall_us']),float(r['cpu_us']))
print("convention cohort opponent budget n reduction_in_own_tricks CI95_lower CI95_upper better same worse worst_trick_increase median_wall_us p95_wall_us median_cpu_us")
for k,g in sorted(groups.items()):
    ds=sorted({d for d,b in g})
    assert len(g)==4*len(ds)
    for budget in (8,32,128):
        delta=[g[d,0][0]-g[d,budget][0] for d in ds]
        avg=s.mean(delta);half=1.96*s.stdev(delta)/math.sqrt(len(delta))
        times=sorted(g[d,budget][1] for d in ds)
        print(*k,budget,len(ds),*(round(v,5) for v in (avg,avg-half,avg+half)),sum(x>0 for x in delta),delta.count(0),sum(x<0 for x in delta),-min(delta),s.median(times),times[math.ceil(.95*len(times))-1],s.median(g[d,budget][2] for d in ds))
