"""B6 matched-cell comparison; evaluate by independent holding, never by world."""
import json, math, statistics as st, sys
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
ints={'id','cohort','own','twelve','keys','group','mode','pilot_dd','hold_dd','look','arm','cells','dd','solves','hits','choice_n','prob_n','success','changed','extreme','uncert_extreme','swaps','paired'}
def rows(tag):return [{k:int(v) if k in ints else float(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,C,A=map(rows,('B6_HAND','B6_CASE','B6_AUDIT'))
assert len(H)==len(A)==24 and len({r['own'] for r in H})==len({r['twelve'] for r in H})==24
assert len(C)==24*2*3 and len({(r['id'],r['look'],r['arm']) for r in C})==len(C)
assert all(r['swaps']==r['paired']==1 for r in A)
byid={r['id']:r for r in H};cases={(r['id'],r['look'],r['arm']):r for r in C}
assert all(r['cells']==byid[r['id']]['keys']*(4,8)[r['look']] and r['dd']<=r['cells'] and r['dd']==r['solves']+r['hits'] for r in C)
assert all(0<=r['success']<=r['prob_n'] and 0<=r['width']<=1.000000001 and 0<=r['uncert_extreme']<=r['extreme']<=1 for r in C)
for r in C:
 h=byid[r['id']];b=(4,8)[r['look']]
 assert r['prob_n']==(b if r['arm']==0 else b*h['keys']) if r['arm']<2 else r['prob_n'] in (b*h['keys']//h['group'],b*h['keys']//h['group']+1)
 assert r['choice_n']==(8+b if r['arm']==0 else 8+b*h['keys'] if r['arm']==1 else 8+b*h['keys']//h['group'])
 if r['arm']==1:assert r['changed']==0 and abs(r['regret']-h['pilot_regret'])<1e-9
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=st.mean(a)
 # Nominal paired holding-level Student intervals, not multiplicity adjusted.
 e=(2.200985*st.stdev(a)/math.sqrt(len(a))) if len(a)==12 else None
 return dict(n=len(a),mean=m,ci95=[m-e,m+e] if e is not None else None,worst=min(a),best=max(a),positive=sum(x>1e-10 for x in a),negative=sum(x< -1e-10 for x in a))
for co in (0,1):
 h=[r for r in H if r['cohort']==co];ids=sorted(r['id'] for r in h);assert len(ids)==12
 emit('B6_PILOT',dict(cohort=co,keys=st.mean(r['keys'] for r in h),group=st.mean(r['group'] for r in h),singleton=sum(r['group']==1 for r in h),median_ms=st.median(r['pilot_ms'] for r in h),max_ms=max(r['pilot_ms'] for r in h),dd=sum(r['pilot_dd'] for r in h),regret=stats([r['pilot_regret'] for r in h]),error=stats([r['pilot_error'] for r in h]),nontrivial=sum(0<r['truth']<1 for r in h),hold_dd=sum(r['hold_dd'] for r in h)))
 for l in range(2):
  for a in range(3):
   q=[cases[i,l,a] for i in ids]
   prev=[cases[i,l-1,a]['ms'] if l else 0 for i in ids]
   emit('B6_COST',dict(cohort=co,look=l,arm=a,cells=sum(r['cells'] for r in q),dd=sum(r['dd'] for r in q),hits=sum(r['hits'] for r in q),median_ms=st.median(r['ms'] for r in q),max_ms=max(r['ms'] for r in q),increment_median_ms=st.median(r['ms']-p for r,p in zip(q,prev)),prob_n_median=st.median(r['prob_n'] for r in q),choice_n_median=st.median(r['choice_n'] for r in q)))
   if a<2:
    emit('B6_PROB',dict(cohort=co,look=l,arm=a,error=stats([r['error'] for r in q]),brier=stats([r['brier'] for r in q]),width=stats([r['width'] for r in q]),max_error=max(r['error'] for r in q),outside=sum(r['outside']>1e-10 for r in q),extremes=sum(r['extreme'] for r in q),uncert_extremes=sum(r['uncert_extreme'] for r in q)))
   if a!=1:
    emit('B6_CHOICE',dict(cohort=co,look=l,arm=a,regret=stats([r['regret'] for r in q]),gain_vs_pilot=stats([byid[r['id']]['pilot_regret']-r['regret'] for r in q]),changed=sum(r['changed'] for r in q),max_regret=max(r['regret'] for r in q)))
  for name,k,a in [('prob_error','error',1),('prob_brier','brier',1),('prob_width','width',1),('choice_regret','regret',2)]:
   d=[cases[i,l,0][k]-cases[i,l,a][k] for i in ids]
   emit('B6_PAIRED',dict(cohort=co,look=l,metric=name,improvement=stats(d)))
  # Descriptive subgroup only: holdout-defined nontrivial outcomes,
  # no inference or tuning from this selection.
  z=[i for i in ids if 0<byid[i]['truth']<1]
  if z:emit('B6_NONTRIVIAL',dict(cohort=co,look=l,n=len(z),iid_error=st.mean(cases[i,l,0]['error'] for i in z),focused_error=st.mean(cases[i,l,1]['error'] for i in z),iid_width=st.mean(cases[i,l,0]['width'] for i in z),focused_width=st.mean(cases[i,l,1]['width'] for i in z)))
emit('B6_AUDIT',dict(holdings=len(H),substitutions=sum(r['swaps'] for r in A),paired_prefixes=sum(r['paired'] for r in A),hold_dd=sum(r['hold_dd'] for r in H)))
print('B6_AGGREGATE_PASS')
