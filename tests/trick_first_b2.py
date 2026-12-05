import sys,statistics as s,math,json
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
floats={'ms','mean_error','analytic_error','rps','analytic_rps','regret','bound','restricted','empirical'}|{f'{c}{t}' for c in ('p','q') for t in range(6,11)}
def rows(tag):return [{k:float(v) if k in floats else int(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,T,C,S,B,A=map(rows,('B2_HAND','B2_TRICK','B2_CHOICE','B2_COST','D1_BOUND','B2_AUDIT'))
assert len(H)==len(A)==24 and len({r['own'] for r in H})==len({r['twelve'] for r in H})==24
assert len(S)==24*4 and len(B)==24*4*3
assert len(T)==4*sum(r['keys'] for r in H)
assert len({(r['id'],r['look'],r['mode'],r['discard']) for r in T})==len(T)
assert len({(r['id'],r['look'],r['co']) for r in B})==len(B)
assert all(r['swaps']==1 for r in A) and all(r['reused']==1 for r in H)
assert all(r['bound']+1e-8>=r['restricted']>=0 and r['empirical']>=-1e-8 for r in B)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=s.mean(a);e=2.200985*s.stdev(a)/math.sqrt(len(a))
 return dict(n=len(a),mean=m,ci95=[m-e,m+e],worst=min(a),best=max(a))
for cohort in (0,1):
 h=[r for r in H if r['cohort']==cohort];ids={r['id'] for r in h};assert len(ids)==12
 for look in range(4):
  q=[r for r in T if r['id'] in ids and r['look']==look]
  def means(fn):return [s.mean(fn(r) for r in q if r['id']==i) for i in sorted(ids)]
  x=[r for r in S if r['id'] in ids and r['look']==look]
  emit('B2_COST',dict(cohort=cohort,look=look,dd=sum(r['dd'] for r in x),median_ms=s.median(r['ms'] for r in x),max_ms=max(r['ms'] for r in x)))
  emit('B2_QUALITY',dict(cohort=cohort,look=look,mean_bias=stats(means(lambda r:r['mean_error'])),mae=stats(means(lambda r:abs(r['mean_error']))),analytic_mae=stats(means(lambda r:abs(r['analytic_error']))),rps=stats(means(lambda r:r['rps'])),analytic_rps=stats(means(lambda r:r['analytic_rps'])),paired_rps_improvement=stats(means(lambda r:r['analytic_rps']-r['rps'])),max_abs_error=max(abs(r['mean_error']) for r in q)))
  for t in range(6,11):
   emit('B2_TAIL',dict(cohort=cohort,look=look,tricks=t,bias=stats(means(lambda r:r[f'p{t}']-r[f'q{t}'])),mae=stats(means(lambda r:abs(r[f'p{t}']-r[f'q{t}'])))))
  choices=[r for r in C if r['id'] in ids and r['look']==look]
  emit('B2_CHOICE',dict(cohort=cohort,look=look,regret=stats([s.mean(r['regret'] for r in choices if r['id']==i) for i in sorted(ids)]),worst=max(r['regret'] for r in choices)))
  for co in range(3):
   q=[r for r in B if r['id'] in ids and r['look']==look and r['co']==co]
   emit('D1_BOUND',dict(cohort=cohort,look=look,co=co,median_bound=s.median(r['bound'] for r in q),max_bound=max(r['bound'] for r in q),median_restricted=s.median(r['restricted'] for r in q),mean_empirical=s.mean(r['empirical'] for r in q),empirical_max=max(r['empirical'] for r in q),mean_unseen=s.mean(r['unseen'] for r in q),mean_orders=s.mean(r['orders'] for r in q),empirical_over_bound=sum(r['empirical']>r['bound']+1e-8 for r in q)))
emit('B2_AUDIT',dict(holdings=len(H),substitutions=sum(r['swaps'] for r in A),reused=sum(r['reused'] for r in H),holdout_dd=sum(r['hold_dd'] for r in A)))
print('B2_AGGREGATE_PASS')
