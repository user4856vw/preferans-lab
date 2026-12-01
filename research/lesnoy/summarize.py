import csv, math, statistics, sys
from collections import defaultdict
path=sys.argv[1]
groups=defaultdict(dict)
with open(path) as f:
    for row in csv.DictReader(f):
        r={k:int(v) for k,v in row.items()}
        key=tuple(r[k] for k in ('convention','cohort','opponent','budget'))
        assert r['t0']+r['t1']+r['t2']==10
        assert (r['deal'],r['variant']) not in groups[key]
        groups[key][r['deal'],r['variant']]=r
def paired(a,b):
    d=[x-y for x,y in zip(a,b)]
    mean=statistics.mean(d)
    se=statistics.stdev(d)/math.sqrt(len(d)) if len(d)>1 else float('nan')
    return mean,mean-1.96*se,mean+1.96*se
print('CV cohort opp budget N contrast delta_whists 95%CI delta_own_tricks 95%CI median_time_ratio p95_candidate_ms worst_delta_whists win tie loss p05_delta_whists direct_whist_delta')
for key,g in sorted(groups.items()):
    deals=sorted({d for d,v in g})
    assert len(g)==6*len(deals)
    for va,vb in [(1,0),(2,0),(3,2),(4,2),(5,4),(5,3),(5,0)]:
        a=[g[d,va] for d in deals];b=[g[d,vb] for d in deals]
        ev=paired([r['utility3']/3 for r in a],[r['utility3']/3 for r in b])
        tricks=paired([r['t'+str(r['hero'])] for r in a],[r['t'+str(r['hero'])] for r in b])
        times=sorted(r['us']/1000 for r in a)
        ratio=statistics.median(r['us'] for r in a)/max(1,statistics.median(r['us'] for r in b))
        deltas=sorted((x['utility3']-y['utility3'])/3 for x,y in zip(a,b))
        worst=deltas[0]
        wins=sum(d>0 for d in deltas);ties=deltas.count(0);loss=len(deltas)-wins-ties
        direct=statistics.mean(x['direct']-y['direct'] for x,y in zip(a,b))
        print(*key,len(deals),f'{va}-{vb}',*(f'{x:.3f}' for x in ev+tricks),f'{ratio:.2f}',f'{times[math.ceil(.95*len(times))-1]:.3f}',f'{worst:.2f}',wins,ties,loss,f'{deltas[math.ceil(.05*len(deltas))-1]:.2f}',f'{direct:.3f}')
