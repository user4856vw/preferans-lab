import json,sys,statistics,math
from pathlib import Path
p=Path(sys.argv[1]); d={}
for line in (p/'search.log').read_text().splitlines():
    k,_,v=line.partition(' ');d.setdefault(k,[]).append(json.loads(v))
rows=d['PAIR'];assert len(rows)==520
def avg(x):return statistics.mean(x)
out=[]
for co in range(3):
 for b in (8,24):
    z=[r for r in rows if r['cohort']==co and r['budget']==b]
    assert len(z)==(128 if co==2 else 66)
    assert len({r['id'] for r in z})==len(z)
    def rate(fn):return avg([int(fn(r)) for r in z])
    summary=dict(cohort=co,budget=b,n=len(z),closed_set=rate(lambda r:r['closed'][2]<7),open_set=rate(lambda r:r['open'][2]<7),open_only_set=rate(lambda r:r['open'][2]<7<=r['closed'][2]),closed_only_set=rate(lambda r:r['closed'][2]<7<=r['open'][2]),closed_low_spade=rate(lambda r:r['leads'][0] in (5,7)),open_low_spade=rate(lambda r:r['leads'][1] in (5,7)),declarer_trick_delta=avg([r['open'][2]-r['closed'][2] for r in z]),scores=[])
    for c in range(4):
     measures={}
     for name,ids in [('first',[0]),('second',[1]),('defenders',[0,1]),('declarer',[2]),('dealer',[3])]:
        v=[sum(r['delta12'][c][j] for j in ids)/12 for r in z];m=avg(v);h=1.96*statistics.stdev(v)/math.sqrt(len(v))
        measures[name]=dict(mean=m,negative=avg([int(x<0) for x in v]),tie=avg([int(x==0) for x in v]),worst=min(v),best=max(v),approx_normal95=[m-h,m+h] if co==2 else None)
     summary['scores'].append(measures)
    out.append(summary);print('SUMMARY',json.dumps(summary),flush=True)
(p/'summary.json').write_text(json.dumps(dict(root=d['ROOT'],replay=d['REPLAY'],score=d['SCORE_FIXTURE'],meta=d['META'],summary=out),indent=2))
print('AK-B-002 PAIRED EXPERIMENT COMPLETED',flush=True)
