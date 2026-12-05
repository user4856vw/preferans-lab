import sys,statistics as s,math,json
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
floats={'gain','delta','worst','ms','rank_ms','ref_ms'}
def rows(tag):return [{k:float(v) if k in floats else int(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,C,T,R=map(rows,('A3D_HAND','A3D_CASE','A3D_COST','A3D_HOLD'))
assert len(H)==len(R)==24 and len({r['own'] for r in H})==len({r['twelve'] for r in H})==24
assert len(C)==24*10*3 and len(T)==24*10
assert len({(r['id'],r['p'],r['co']) for r in C})==len(C)
assert len({(r['id'],r['p']) for r in T})==len(T)
assert all(r['audit']==1 for r in H)
assert all(r['dd']<=r['keys']*r['worlds'] for r in T)
assert all(r['match']<=r['recall'] for r in C)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=s.mean(a);e=2.200985*s.stdev(a)/math.sqrt(len(a))
 return dict(n=len(a),mean=m,ci95=[m-e,m+e],up=sum(x>1e-8 for x in a),down=sum(x< -1e-8 for x in a),worst=min(a),best=max(a))
for cohort in (0,1):
 h=[r for r in H if r['cohort']==cohort];ids={r['id'] for r in h};assert len(ids)==12
 for co in range(3):
  z={r['id']:r for r in C if r['id'] in ids and r['co']==co and r['p']==0}
  for p in range(10):
   q=[r for r in C if r['id'] in ids and r['co']==co and r['p']==p]
   assert len(q)==12
   emit('A3D_POLICY',dict(cohort=cohort,co=co,p=p,recall=sum(r['recall'] for r in q),match=sum(r['match'] for r in q),gain=stats([r['gain'] for r in q]),vs_ref=stats([r['delta'] for r in q]),vs_discard_only=stats([r['gain']-z[r['id']]['gain'] for r in q]),world_down=sum(r['down'] for r in q),world_up=sum(r['up'] for r in q),world_n=len(q)*64,worst_world=min(r['worst'] for r in q),rank_strength_median=s.median(r['ref_rank_strength'] for r in q),rank_analytic_median=s.median(r['ref_rank_analytic'] for r in q)))
 for p in range(10):
  q=[r for r in T if r['id'] in ids and r['p']==p]
  emit('A3D_COST',dict(cohort=cohort,p=p,dd=sum(r['dd'] for r in q),max_dd=max(r['dd'] for r in q),median_ms=s.median(r['ms'] for r in q),max_ms=max(r['ms'] for r in q),total_ms=sum(r['ms'] for r in q),mean_keys=s.mean(r['keys'] for r in q)))
 emit('A3D_REFERENCE',dict(cohort=cohort,dd=sum(r['ref_dd'] for r in h),median_ms=s.median(r['ref_ms'] for r in h),max_ms=max(r['ref_ms'] for r in h),rank_median_ms=s.median(r['rank_ms'] for r in h),rank_max_ms=max(r['rank_ms'] for r in h),mean_all_keys=s.mean(r['keys'] for r in h)))
emit('A3D_AUDIT',dict(holdings=len(H),substitutions=sum(r['audit'] for r in H),holdout_dd=sum(r['dd'] for r in R),heldout_worlds=len(H)*64))
print('A3D_AGGREGATE_PASS')
