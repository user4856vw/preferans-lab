import json,sys,statistics,math
from pathlib import Path
lines=Path(sys.argv[1]).read_text().splitlines()
def rows(tag):return [json.loads(x[len(tag)+1:]) for x in lines if x.startswith(tag+' ')]
offers=rows('OFFER');cases=rows('CASE');cohorts=rows('COHORT')
assert cohorts and 'P0.4b BENCHMARK COMPLETED' in lines
def level(b):return 6+(b-(b>15))//5
def mode(b):return (b-(b>15))%5
def pct(x,y):return x/y if y else None
def summarize(rs,endpoint):
    available=[r for r in rs if r[endpoint]['n']]
    if not available:return {'n_hands':0}
    ds=[(r[endpoint]['new_sum3']-r[endpoint]['old_sum3'])/(3*r[endpoint]['n']) for r in available]
    m=statistics.mean(ds);se=statistics.stdev(ds)/math.sqrt(len(ds)) if len(ds)>1 else None
    n=sum(r[endpoint]['n'] for r in available)
    changed=[r for r in available if not r['equivalent_only']]
    return dict(n_hands=len(available),n_worlds=n,mean_delta=m,
      approx95=[m-1.96*se,m+1.96*se] if se is not None else None,
      old_mean=statistics.mean(r[endpoint]['old_sum3']/(3*r[endpoint]['n']) for r in available),
      new_mean=statistics.mean(r[endpoint]['new_sum3']/(3*r[endpoint]['n']) for r in available),
      improved_hands=sum(x>0 for x in ds),worse_hands=sum(x<0 for x in ds),tied_hands=sum(x==0 for x in ds),
      worst_hand=min(ds),best_hand=max(ds),worst_world=min(r[endpoint]['min3']/3 for r in available),
      downside_worlds=sum(r[endpoint]['down'] for r in available),
      downside_pooled=pct(sum(r[endpoint]['down'] for r in available),n),
      downside_equal_hand=statistics.mean(r[endpoint]['down']/r[endpoint]['n'] for r in available),
      downside_changed=pct(sum(r[endpoint]['down'] for r in changed),sum(r[endpoint]['n'] for r in changed)),
      old_made_equal_hand=statistics.mean(r[endpoint]['old_made']/r[endpoint]['n'] for r in available),
      new_made_equal_hand=statistics.mean(r[endpoint]['new_made']/r[endpoint]['n'] for r in available),
      new_set_old_made=sum(r[endpoint]['new_set_old_made'] for r in available),
      old_set_new_made=sum(r[endpoint]['old_set_new_made'] for r in available))
for g in cohorts:
    co,st=g['co'],g['streak']
    os=[r for r in offers if (r['co'],r['streak'])==(co,st)]
    rs=[r for r in cases if (r['co'],r['streak'])==(co,st)]
    assert len(os)==g['offered'] and len(rs)==g['ordinary']
    assert len({r['id'] for r in os})==len(os) and len({r['id'] for r in rs})==len(rs)
    assert {r['id'] for r in rs}=={r['id'] for r in os if r['owner']>=0 and r['high']!=15}
    assert all(r['actual']['n']==1 and r['uniform']['n']==128 and 0<=r['conditioned']['n']<=64 for r in rs)
    if not rs:
        print('SUMMARY',json.dumps(g),flush=True);continue
    changed=[r for r in rs if not r['equivalent_only']]
    times=sorted(r['ms'] for r in rs)
    base=dict(**g,changed=len(changed),confirmed=sum(r['confirmed'] for r in rs),proof=sum(r['proof'] for r in rs),
      level_upgrades=sum(level(r['chosen'])>level(r['old']) for r in rs),
      denomination_changes=sum(mode(r['chosen'])!=mode(r['old']) for r in rs),
      same_bid_new_discard=sum(r['chosen']==r['old'] and not r['equivalent_only'] for r in rs),
      conditional_complete=sum(r['conditioned']['n']==64 for r in rs),conditional_partial=sum(0<r['conditioned']['n']<64 for r in rs),
      conditional_zero=sum(r['conditioned']['n']==0 for r in rs),
      conditional_draws=sum(r['conditional_draws'] for r in rs),
      dd_requests=sum(r['dd'] for r in rs),latency_median_ms=statistics.median(times),latency_p95_ms=times[math.ceil(.95*len(times))-1],latency_max_ms=max(times))
    base.update({e:summarize(rs,e) for e in ('actual','uniform','conditioned','proposal')})
    base['conditional_full_only']=summarize([r for r in rs if r['conditioned']['n']==64],'conditioned')
    print('SUMMARY',json.dumps(base),flush=True)
    for name,subset in [('own_lead',[r for r in rs if r['leader']==r['owner']]),('opponent_lead',[r for r in rs if r['leader']!=r['owner']]),('changed',changed)]:
        print('SUBGROUP',json.dumps(dict(co=co,streak=st,group=name,n=len(subset),actual=summarize(subset,'actual'),uniform=summarize(subset,'uniform'),conditioned=summarize(subset,'conditioned'))),flush=True)
    for e in ('actual','uniform','conditioned'):
        worst=sorted([r for r in rs if r[e]['n']],key=lambda r:(r[e]['new_sum3']-r[e]['old_sum3'])/r[e]['n'])[:3]
        print('WORST',json.dumps(dict(co=co,streak=st,endpoint=e,cases=[dict(id=r['id'],old=r['old'],new=r['chosen'],old_discard=r['old_discard'],new_discard=r['new_discard'],mean_delta=(r[e]['new_sum3']-r[e]['old_sum3'])/(3*r[e]['n']),worst_world=r[e]['min3']/3,n=r[e]['n']) for r in worst])),flush=True)
