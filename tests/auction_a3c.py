import sys,statistics as s,math,json
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
floats={'ms','gain','predicted','model_gain','delta_error','base_error','fg','fv','hg','hv','oracle'}
def rows(tag):return [{k:float(v) if k in floats else int(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,C,F,T,R=map(rows,('A3C_HAND','A3C_CASE','A3C_FACT','A3C_COST','A3C_HOLD'))
assert len(H)==len(R)==24 and len({r['own'] for r in H})==24
assert len(C)==24*3*4*6 and len(F)==24*3*4 and len(T)==24*6
assert len({(r['id'],r['co'],r['w'],r['k']) for r in C})==len(C)
assert len({(r['id'],r['co'],r['w']) for r in F})==len(F)
assert len({(r['id'],r['k']) for r in T})==len(T)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=s.mean(a);e=2.200985*s.stdev(a)/math.sqrt(len(a))
 return dict(n=len(a),mean=m,ci95=[m-e,m+e],up=sum(x>1e-8 for x in a),down=sum(x< -1e-8 for x in a),worst=min(a),best=max(a))
for cohort in (0,1):
 h=[r for r in H if r['cohort']==cohort];assert len(h)==12
 ids={r['id'] for r in h}
 for co in range(3):
  factors={k:[] for k in ('declaration_greedy','declaration_vote','tactics_fixed','tactics_hybrid','interaction','total_error')}
  for r in h:
   q=[x for x in F if x['id']==r['id'] and x['co']==co];assert len(q)==4
   for k,fn in [('declaration_greedy',lambda x:x['hg']-x['fg']),('declaration_vote',lambda x:x['hv']-x['fv']),('tactics_fixed',lambda x:x['fv']-x['fg']),('tactics_hybrid',lambda x:x['hv']-x['hg']),('interaction',lambda x:x['hv']-x['hg']-x['fv']+x['fg']),('total_error',lambda x:x['fg']-x['hv'])]:
    factors[k].append(s.mean(map(fn,q)))
  emit('A3C_FACTOR',dict(cohort=cohort,co=co,**{k:stats(v) for k,v in factors.items()}))
  for k in range(6):
   gains=[];g0=[];bias=[];model=[];sampling=[];delta=[];base=[];absdelta=[];changed=0;worst=0
   for r in h:
    q=[x for x in C if x['id']==r['id'] and x['co']==co and x['k']==k]
    z=[x for x in C if x['id']==r['id'] and x['co']==co and x['k']==0]
    assert len(q)==len(z)==4 and len({x['action'] for x in q})==1
    assert q[0]['action'] in (-1,r['cont'],r['baseline'])
    changed+=q[0]['action']!=r['baseline']
    g=s.mean(x['gain'] for x in q);gains.append(g);g0.append(g-s.mean(x['gain'] for x in z))
    p=s.mean(x['model_gain'] for x in q)
    bias.append(q[0]['predicted']-g);model.append(p-g);sampling.append(q[0]['predicted']-p)
    delta.append(s.mean(x['delta_error'] for x in q));base.append(s.mean(x['base_error'] for x in q));absdelta.append(s.mean(abs(x['delta_error']) for x in q));worst=min(worst,*(x['gain'] for x in q))
   emit('A3C_POLICY',dict(cohort=cohort,co=co,k=k,**stats(gains),changed=changed,worst_world=worst,paired_vs_greedy=stats(g0),prediction_bias=stats(bias),same_world_model_error=stats(model),sampling_selection_gap=stats(sampling),continuation_error=stats(delta),baseline_error=stats(base),mean_abs_continuation_error=s.mean(absdelta)))
 for k in range(6):
  times=[r['ms'] for r in T if r['id'] in ids and r['k']==k]
  candidates=[r for r in h if any(x['id']==r['id'] and x['k']==k and x['action']!=r['baseline'] for x in C)]
  emit('A3C_COST',dict(cohort=cohort,k=k,median_ms=s.median(times),max_ms=max(times),total_ms=sum(times),potential_escalation=len(candidates)))
emit('A3C_AUDIT',dict(holdings=len(H),fit_views=sum(r['views'] for r in H),fit_swaps=sum(r['swaps'] for r in H),fit_distinct=sum(r['distinct'] for r in H),hold_reference_dd=sum(r['dd'] for r in R),hold_refviews=sum(r['refviews'] for r in R),hold_refswaps=sum(r['refswaps'] for r in R),hold_cheapviews=sum(r['cheapviews'] for r in R),hold_cheapswaps=sum(r['cheapswaps'] for r in R)))
print('A3C_AGGREGATE_PASS')
