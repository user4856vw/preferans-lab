import sys,statistics as s,math,json
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
floats={'ms','rank_ms','gain','regret','mean_error','rps','tail_mae','tail_max','delta_full','bound','hold_diff'}
def rows(tag):return [{k:float(v) if k in floats else int(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,C,T,R,A=map(rows,('B4_HAND','B4_CASE','B4_COST','B4_REMOVE','B4_AUDIT'))
assert len(H)==len(A)==24 and len({r['own'] for r in H})==len({r['twelve'] for r in H})==24
assert len(C)==24*6*2*5 and len(T)==24*6*2
assert len({(r['id'],r['look'],r['policy'],r['mode']) for r in C})==len(C)
assert len({(r['id'],r['look'],r['policy']) for r in T})==len(T)
assert all(r['swaps']==1 and r['paired']==1 for r in A)
assert all(r['bound']>0 for r in R)
hmap={r['id']:r for r in H};tmap={(r['id'],r['look'],r['policy']):r for r in T}
cmap={(r['id'],r['look'],r['policy'],r['mode']):r for r in C}
for r in T:
 assert 5<=r['active']<=hmap[r['id']]['keys']
 assert r['active']+r['eliminated']==hmap[r['id']]['keys']
 assert r['dd']<=r['cells']<=hmap[r['id']]['keys']*r['worlds']
 assert r['worlds']==2**r['look']
 if r['look']:
  prev=tmap[(r['id'],r['look']-1,r['policy'])]
  assert r['cells']>=prev['cells'] and r['dd']>=prev['dd'] and r['active']<=prev['active']
 if r['policy']==0: assert r['eliminated']==0 and r['cells']==hmap[r['id']]['keys']*r['worlds']
 else: assert r['dd']<=tmap[(r['id'],r['look'],0)]['dd']
assert sum(r['eliminated'] for r in T if r['policy']==1 and r['look']==5)==len(R)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=s.mean(a);e=2.200985*s.stdev(a)/math.sqrt(len(a))
 return dict(n=len(a),mean=m,ci95=[m-e,m+e],up=sum(x>1e-8 for x in a),down=sum(x< -1e-8 for x in a),worst=min(a),best=max(a))
for cohort in (0,1):
 h=[r for r in H if r['cohort']==cohort];ids=sorted(r['id'] for r in h);assert len(ids)==12
 for look in range(6):
  for policy in (0,1):
   ts=[tmap[(i,look,policy)] for i in ids];full=sum(tmap[(i,look,0)]['dd'] for i in ids)
   dd=sum(r['dd'] for r in ts)
   emit('B4_COST',dict(cohort=cohort,look=look,worlds=2**look,policy=policy,dd=dd,solves=sum(r['solves'] for r in ts),hits=sum(r['hits'] for r in ts),cells=sum(r['cells'] for r in ts),median_ms=s.median(r['ms'] for r in ts),max_ms=max(r['ms'] for r in ts),mean_active=s.mean(r['active'] for r in ts),eliminated=sum(r['eliminated'] for r in ts),dd_saved=full-dd))
   q=[cmap[(i,look,policy,m)] for i in ids for m in range(5)]
   def avg(fn):return [s.mean(fn(cmap[(i,look,policy,m)]) for m in range(5)) for i in ids]
   increment=[s.mean(cmap[(i,look,policy,m)]['gain']-cmap[(i,look-1,policy,m)]['gain'] for m in range(5)) for i in ids] if look else [0]*12
   emit('B4_QUALITY',dict(cohort=cohort,look=look,policy=policy,gain=stats(avg(lambda r:r['gain'])),regret=stats(avg(lambda r:r['regret'])),max_regret=max(r['regret'] for r in q),mean_error=stats(avg(lambda r:r['mean_error'])),rps=stats(avg(lambda r:r['rps'])),tail_mae=stats(avg(lambda r:r['tail_mae'])),max_tail_error=max(r['tail_max'] for r in q),increment=stats(increment),delta_full=stats(avg(lambda r:r['delta_full'])),changed=sum(r['changed'] for r in q)))
 q=[r for r in R if r['id'] in ids]
 emit('B4_PRUNE',dict(cohort=cohort,removed=len(q),negative_holdout_witness=sum(r['hold_diff']<0 for r in q),worst_holdout_witness=min((r['hold_diff'] for r in q),default=None),median_rank_ms=s.median(r['rank_ms'] for r in h),hold_dd=sum(r['hold_dd'] for r in h)))
emit('B4_AUDIT',dict(holdings=len(H),substitutions=sum(r['swaps'] for r in A),paired_prefix_checks=sum(r['paired'] for r in A),removals=len(R)))
print('B4_AGGREGATE_PASS')
