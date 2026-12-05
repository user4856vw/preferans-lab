import sys,statistics as s,math,json
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
floats={'ms','fit_ms','score','gain','regret','uniform_bias','capacity_bias','uniform_rps','capacity_rps'}
def rows(tag):return [{k:float(v) if k in floats else int(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,T,C,A,U=map(rows,('B3_HAND','B3_TABLE','B3_CASE','B3_ANALYTIC','B3_AUDIT'))
assert len(H)==len(U)==24 and len({r['own'] for r in H})==24
assert len(T)==12 and len({r['shard'] for r in T})==12 and all(r['entries']==3072 for r in T)
assert len(C)==24*5*8 and len(A)==24*4
assert len({(r['id'],r['mode'],r['model']) for r in C})==len(C)
assert len({(r['id'],r['model']) for r in A})==len(A)
assert all(r['swaps']==1 for r in U)
assert all(r['candidates']==66 if r['model']>=2 else 1<=r['candidates']<=10 for r in A)
assert all(r['fit_dd']<=32*r['keys'] and r['hold_dd']<=128*r['keys'] for r in H)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=s.mean(a);e=2.200985*s.stdev(a)/math.sqrt(len(a))
 return dict(n=len(a),mean=m,ci95=[m-e,m+e],worst=min(a),best=max(a))
emit('B3_STARTUP',dict(median_ms=s.median(r['ms'] for r in T),max_ms=max(r['ms'] for r in T),bytes=sorted(set(r['bytes'] for r in T)),partitions=sorted(set(r['partitions'] for r in T))))
for cohort in (0,1):
 h=[r for r in H if r['cohort']==cohort];ids={r['id'] for r in h};assert len(ids)==12
 for model in range(4):
  q=[r for r in A if r['id'] in ids and r['model']==model]
  emit('B3_ANALYTIC_COST',dict(cohort=cohort,model=model,median_us=1000*s.median(r['ms'] for r in q),max_us=1000*max(r['ms'] for r in q),mean_candidates=s.mean(r['candidates'] for r in q)))
 q={r['id']:{r2['model']:r2['discard'] for r2 in A if r2['id']==r['id']} for r in h}
 emit('B3_DISCARD_CHANGES',dict(cohort=cohort,capacity_restricted=sum(x[0]!=x[1] for x in q.values()),capacity_exhaustive=sum(x[2]!=x[3] for x in q.values()),exhaustive_uniform=sum(x[0]!=x[2] for x in q.values()),exhaustive_capacity=sum(x[1]!=x[3] for x in q.values())))
 for model in range(8):
  q=[r for r in C if r['id'] in ids and r['model']==model]
  def mean_by_hand(fn):return [s.mean(fn(r) for r in q if r['id']==i) for i in sorted(ids)]
  emit('B3_QUALITY',dict(cohort=cohort,model=model,gain=stats(mean_by_hand(lambda r:r['gain'])),regret=stats(mean_by_hand(lambda r:r['regret'])),max_regret=max(r['regret'] for r in q),uniform_mae=stats(mean_by_hand(lambda r:abs(r['uniform_bias']))),capacity_mae=stats(mean_by_hand(lambda r:abs(r['capacity_bias']))),rps_improvement=stats(mean_by_hand(lambda r:r['uniform_rps']-r['capacity_rps']))))
 emit('B3_DD_COST',dict(cohort=cohort,mean_keys=s.mean(r['keys'] for r in h),fit_dd=sum(r['fit_dd'] for r in h),hold_dd=sum(r['hold_dd'] for r in h),median_ms=s.median(r['fit_ms'] for r in h),max_ms=max(r['fit_ms'] for r in h)))
emit('B3_AUDIT',dict(holdings=len(H),substitutions=sum(r['swaps'] for r in U)))
print('B3_AGGREGATE_PASS')
