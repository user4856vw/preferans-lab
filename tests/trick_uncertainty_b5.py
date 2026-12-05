"""Holding-level paired analysis of B5 sampling arms and prospective signals."""
import json, math, statistics as s, sys
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
ints={'id','cohort','own','twelve','keys','suit','unknown','hold_dd','arm','look','worlds','dd','solves','hits','mode','extremes','noncert','swaps','census'}
def rows(tag):return [{k:int(v) if k in ints else float(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,C,A,T,U=map(rows,('B5_HAND','B5_COST','B5_ALL','B5_CASE','B5_AUDIT'))
assert len(H)==len(U)==24 and len({r['own'] for r in H})==len({r['twelve'] for r in H})==24
assert len(C)==len(A)==24*2*5 and len(T)==24*2*5*5
assert len({(r['id'],r['arm'],r['look']) for r in C})==len(C)
assert len({(r['id'],r['arm'],r['look']) for r in A})==len(A)
assert len({(r['id'],r['arm'],r['look'],r['mode']) for r in T})==len(T)
assert sum(r['census'] for r in U)==1 and all(r['swaps']==1 for r in U)
keys={r['id']:r['keys'] for r in H}
assert all(r['dd']<=keys[r['id']]*r['worlds'] and r['solves']+r['hits']==r['dd'] for r in C)
assert all(0<=r['noncert']<=r['extremes']<=5 and 0<=r['width']<=1.000000001 and r['bound']>=0 for r in T)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=s.mean(a);e=2.200985*s.stdev(a)/math.sqrt(len(a))
 return dict(n=len(a),mean=m,ci95=[m-e,m+e],worst=min(a),best=max(a),positive=sum(x>1e-10 for x in a),negative=sum(x< -1e-10 for x in a))
def ranks(a):
 out=[0.]*len(a);ids=sorted(range(len(a)),key=a.__getitem__);i=0
 while i<len(ids):
  j=i+1
  while j<len(ids) and a[ids[i]]==a[ids[j]]:j+=1
  for k in ids[i:j]:out[k]=(i+j-1)/2
  i=j
 return out
def rho(a,b):
 x,y=ranks(a),ranks(b)
 return s.correlation(x,y) if s.pstdev(x) and s.pstdev(y) else None
for co in (0,1):
 h=[r for r in H if r['cohort']==co];ids=sorted(r['id'] for r in h);assert len(ids)==12
 emit('B5_PANEL',dict(cohort=co,mean_keys=s.mean(r['keys'] for r in h),mean_unknown=s.mean(r['unknown'] for r in h),zero_unknown=sum(r['unknown']==0 for r in h),prep_median_ms=s.median(r['prep_ms'] for r in h),hold_dd=sum(r['hold_dd'] for r in h)))
 for l in range(5):
  for a in range(2):
   c=[r for r in C if r['id'] in ids and r['look']==l and r['arm']==a]
   prev={r['id']:r['ms'] for r in C if r['id'] in ids and r['look']==l-1 and r['arm']==a}
   emit('B5_COST',dict(cohort=co,arm=a,look=l,worlds=c[0]['worlds'],dd=sum(r['dd'] for r in c),solves=sum(r['solves'] for r in c),hits=sum(r['hits'] for r in c),median_ms=s.median(r['ms'] for r in c),max_ms=max(r['ms'] for r in c),increment_median_ms=s.median(r['ms']-prev.get(r['id'],0.) for r in c)))
   q=[r for r in T if r['id'] in ids and r['look']==l and r['arm']==a]
   z=[r for r in A if r['id'] in ids and r['look']==l and r['arm']==a]
   def byhand(k):return [s.mean(r[k] for r in q if r['id']==i) for i in ids]
   emit('B5_QUALITY',dict(cohort=co,arm=a,look=l,all_mae=stats([r['mae'] for r in z]),all_rps=stats([r['rps'] for r in z]),all_tail=stats([r['tail'] for r in z]),selected_mae=stats(byhand('mae')),selected_tail=stats(byhand('tail')),gain=stats(byhand('gain')),regret=stats(byhand('regret')),max_regret=max(r['regret'] for r in q),max_tail_error=max(r['tailmax'] for r in q),future=stats(byhand('future')),tailbenefit=stats(byhand('tailbenefit')),tail_width=s.mean(r['width'] for r in q),mean_width=s.mean(r['meanwidth'] for r in q),median_regret_bound=s.median(r['bound'] for r in q),tail_outside=sum(r['outside']>1e-10 for r in q),mean_outside=sum(r['meanoutside']>1e-10 for r in q),extremes=sum(r['extremes'] for r in q),noncert=sum(r['noncert'] for r in q)))
  x={(r['id'],r['arm']):r for r in A if r['id'] in ids and r['look']==l}
  y={(r['id'],r['mode'],r['arm']):r for r in T if r['id'] in ids and r['look']==l}
  emit('B5_PAIRED',dict(cohort=co,look=l,all_mae_improvement=stats([x[i,0]['mae']-x[i,1]['mae'] for i in ids]),all_rps_improvement=stats([x[i,0]['rps']-x[i,1]['rps'] for i in ids]),all_tail_improvement=stats([x[i,0]['tail']-x[i,1]['tail'] for i in ids]),selected_gain=stats([s.mean(y[i,m,1]['gain']-y[i,m,0]['gain'] for m in range(5)) for i in ids]),regret_improvement=stats([s.mean(y[i,m,0]['regret']-y[i,m,1]['regret'] for m in range(5)) for i in ids])))
 # Prospective signals at eight worlds, no fitted coefficients or thresholds.
 for a in (0,1):
  q=[r for r in T if r['id'] in ids and r['look']==1 and r['arm']==a]
  features={k:[s.mean(r[k] for r in q if r['id']==i) for i in ids] for k in ('gap','sd','risk','width','bound')}
  features['keys']=[keys[i] for i in ids]
  targets={k:[s.mean(r[k] for r in q if r['id']==i) for i in ids] for k in ('regret','tail','future','tailbenefit')}
  # Top-quartile descriptive prioritization only, fixed directions from
  # prior expectation; ties broken by id, never select direction from labels.
  for feature,x in features.items():
   direction=-1 if feature=='gap' else 1
   top=set(sorted(range(12),key=lambda j:(-direction*x[j],ids[j]))[:3])
   for target,y in targets.items():
    truth=set(sorted(range(12),key=lambda j:(-y[j],ids[j]))[:3])
    emit('B5_SIGNAL',dict(cohort=co,arm=a,feature=feature,target=target,rho=rho(x,y),top3_overlap=len(top&truth)))
emit('B5_AUDIT',dict(holdings=len(H),substitutions=sum(r['swaps'] for r in U),full_rank_censuses=sum(r['census'] for r in U),holdout_dd=sum(r['hold_dd'] for r in H)))
print('B5_AGGREGATE_PASS')
