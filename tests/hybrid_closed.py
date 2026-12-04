import json,sys,statistics,math
from pathlib import Path
lines=[s for p in sys.argv[1:] for s in Path(p).read_text().splitlines()]
def rows(tag):return [json.loads(s[len(tag)+1:]) for s in lines if s.startswith(tag+' ')]
offers,cases,cohorts,audits,lat=map(rows,('OFFER','CASE','COHORT','AUDIT','LATENCY'))
def emit(tag,x):print(tag,json.dumps(x,sort_keys=True),flush=True)
def level(b):return 6+(b-(b>15))//5
def avg(x):return statistics.mean(x)
def stat(ds):
    if not ds:return {'n':0}
    m=avg(ds);se=statistics.stdev(ds)/math.sqrt(len(ds)) if len(ds)>1 else None
    return dict(n=len(ds),mean=m,ci95_normal=[m-1.96*se,m+1.96*se] if se is not None else None,
      up=sum(x>0 for x in ds),down=sum(x<0 for x in ds),tied=sum(x==0 for x in ds),
      worst=min(ds),best=max(ds))
def delta(r,e):return (r['new'][e]-r['old'][e])/3
def detail(rs):
    if not rs:return {'n':0}
    a=[r['old']['tricks']>=level(r['old_bid']) for r in rs]
    b=[r['new']['tricks']>=level(r['new_bid']) for r in rs]
    return dict(n=len(rs),conditional=stat([delta(r,'conditional3') for r in rs]),
      automatic=stat([delta(r,'automatic3') for r in rs]),old_made=sum(a),new_made=sum(b),
      newly_set=sum(x and not y for x,y in zip(a,b)),rescued=sum(not x and y for x,y in zip(a,b)),
      old_unplayed=sum(not r['old']['whist'] for r in rs),new_unplayed=sum(not r['new']['whist'] for r in rs),
      old_dd_gap=avg([r['old']['tricks']-r['old']['dd'] for r in rs]),new_dd_gap=avg([r['new']['tricks']-r['new']['dd'] for r in rs]))
def latency(rs):
    if not rs:return {'n':0}
    def q(xs):
        a=sorted(xs);return dict(median=statistics.median(a),p95=a[math.ceil(.95*len(a))-1],maximum=a[-1])
    return dict(n=len(rs),old_ms=q([r['old']['ms'] for r in rs]),new_ms=q([r['new']['ms'] for r in rs]),
      old_cpu_ms=q([r['old']['cpu_ms'] for r in rs]),new_cpu_ms=q([r['new']['cpu_ms'] for r in rs]),
      paired_ms=stat([r['new']['ms']-r['old']['ms'] for r in rs]),
      old_dd=sum(r['old']['dd_requests'] for r in rs),new_dd=sum(r['new']['dd_requests'] for r in rs),
      old_solves=sum(r['old']['solves'] for r in rs),new_solves=sum(r['new']['solves'] for r in rs),
      old_hits=sum(r['old']['hits'] for r in rs),new_hits=sum(r['new']['hits'] for r in rs),
      budget_limited=sum(r['budget_limited'] for r in rs),unchanged=sum(r['identical'] for r in rs))
for co in sorted({r['co'] for r in cohorts}):
    cs=[r for r in cohorts if r['co']==co];os=[r for r in offers if r['co']==co]
    ls=[r for r in lat if r['co']==co]
    expected={r['id'] for r in os if r['owner']>=0 and r['high']!=15}
    assert len(os)==sum(r['offered'] for r in cs)==len({r['id'] for r in os})
    assert len(ls)==len(expected)==len({r['id'] for r in ls}) and {r['id'] for r in ls}==expected
    emit('LATENCY_SUMMARY',dict(co=co,all=latency(ls),warm_suit=latency([r for r in ls if not r['first_in_process']]),
      hybrid_first=latency([r for r in ls if r['hybrid_first']]),rev3_first=latency([r for r in ls if not r['hybrid_first']]),
      holdout=stat([r['holdout_mean3']/3 for r in ls]),holdout_down=sum(r['holdout_down'] for r in ls),
      holdout_worlds=sum(r['holdout_n'] for r in ls),holdout_worst=min((r['holdout_min3']/3 for r in ls),default=0)))
    for pol in (0,1):
        rs=[r for r in cases if r['co']==co and r['policy']==pol]
        assert len(rs)==len(expected)==len({r['id'] for r in rs}) and {r['id'] for r in rs}==expected
        for r in rs:
            for k in ('old','new'):
                assert len(r[k]['path'])==30 and len(set(r[k]['path']))==30 and sum(r[k]['all_tricks'])==10
        emit('SUMMARY',dict(co=co,policy=pol,offered=len(os),allpass=sum(r['allpass'] for r in cs),
          misere=sum(r['misere'] for r in cs),all=detail(rs),changed=detail([r for r in rs if not r['identical']]),
          own_lead=detail([r for r in rs if r['owner']==r['leader']]),opponent_lead=detail([r for r in rs if r['owner']!=r['leader']])))
        for e in ('conditional3','automatic3'):
            emit('WORST',dict(co=co,policy=pol,endpoint=e,cases=[dict(id=r['id'],old_bid=r['old_bid'],new_bid=r['new_bid'],
              old_discard=r['old_discard'],new_discard=r['new_discard'],old_tricks=r['old']['tricks'],new_tricks=r['new']['tricks'],
              old_dd=r['old']['dd'],new_dd=r['new']['dd'],gain=delta(r,e)) for r in sorted(rs,key=lambda r:delta(r,e))[:3]]))
for a in audits:emit('AUDIT',a)
# Cross-convention clustered summaries: same underlying deal appears in all
# conventions, never pretend these are independent hands.
if len(cohorts)==6:
    assert {(r['co'],r['shard']) for r in cohorts}=={(c,s) for c in range(3) for s in range(2)}
    assert len(offers)==108
    by_id={i:[r for r in offers if r['id']==i] for i in range(36)}
    for g in by_id.values():
        assert len(g)==3 and len({(r['seed'],r['owner'],r['high']) for r in g})==1
    ids=sorted({r['id'] for r in lat})
    assert all(len([r for r in lat if r['id']==i])==3 for i in ids)
    emit('ALL_LATENCY',dict(all=latency(lat),warm_suit=latency([r for r in lat if not r['first_in_process']]),
      hybrid_first=latency([r for r in lat if r['hybrid_first']]),rev3_first=latency([r for r in lat if not r['hybrid_first']]),
      first_in_process=latency([r for r in lat if r['first_in_process']]),distinct_deals=len(ids)))
    for pol in (0,1):
        for e in ('conditional3','automatic3'):
            ds=[]
            for i in ids:
                g=[r for r in cases if r['id']==i and r['policy']==pol];assert len(g)==3
                ds.append(avg([delta(r,e) for r in g]))
            emit('CLUSTERED',dict(policy=pol,endpoint=e,stats=stat(ds)))
    emit('CLUSTERED_DD',stat([avg([r['holdout_mean3']/3 for r in lat if r['id']==i]) for i in ids]))
    emit('TOTAL_AUDIT',{k:sum(r[k] for r in audits) for k in ('executed','views','swaps','distinct','decisions','contract_swaps')})
    print('H5A_AGGREGATE_COMPLETE',flush=True)
