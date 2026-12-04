import json,sys,statistics,math
from pathlib import Path
lines=[s for p in sys.argv[1:] for s in Path(p).read_text().splitlines()]
def rows(tag):return [json.loads(s[len(tag)+1:]) for s in lines if s.startswith(tag+' ')]
offers,cases,cohorts,audits=map(rows,('OFFER','CASE','COHORT','AUDIT'))
def level(b):return 6+(b-(b>15))//5
def avg(a):return statistics.mean(a) if a else None
def summarize(rs,endpoint):
    ds=[(r['new'][endpoint]-r['old'][endpoint])/3 for r in rs]
    if not ds:return {'n':0}
    m=avg(ds);se=statistics.stdev(ds)/math.sqrt(len(ds)) if len(ds)>1 else None
    return dict(n=len(ds),old_mean=avg([r['old'][endpoint]/3 for r in rs]),new_mean=avg([r['new'][endpoint]/3 for r in rs]),
      gain=m,ci95=[m-1.96*se,m+1.96*se] if se is not None else None,up=sum(x>0 for x in ds),down=sum(x<0 for x in ds),
      tied=sum(x==0 for x in ds),down_fraction=sum(x<0 for x in ds)/len(ds),worst=min(ds),best=max(ds))
def detail(rs):
    if not rs:return {'n':0}
    old_made=[r['old']['tricks']>=level(r['old_bid']) for r in rs]
    new_made=[r['new']['tricks']>=level(r['new_bid']) for r in rs]
    return dict(n=len(rs),conditional=summarize(rs,'conditional3'),automatic=summarize(rs,'automatic3'),
      old_made=sum(old_made),new_made=sum(new_made),new_set_old_made=sum(a and not b for a,b in zip(old_made,new_made)),
      old_set_new_made=sum(not a and b for a,b in zip(old_made,new_made)),
      old_unplayed=sum(not r['old']['whist'] for r in rs),new_unplayed=sum(not r['new']['whist'] for r in rs),
      old_dd_gap=avg([r['old']['tricks']-r['old']['dd'] for r in rs]),new_dd_gap=avg([r['new']['tricks']-r['new']['dd'] for r in rs]),
      old_below_dd=sum(r['old']['tricks']<r['old']['dd'] for r in rs),new_below_dd=sum(r['new']['tricks']<r['new']['dd'] for r in rs),
      old_above_dd=sum(r['old']['tricks']>r['old']['dd'] for r in rs),new_above_dd=sum(r['new']['tricks']>r['new']['dd'] for r in rs))
for co in sorted({r['co'] for r in cohorts}):
    for fresh in (0,1):
        cs=[r for r in cohorts if r['co']==co and r['fresh']==fresh]
        os=[r for r in offers if r['co']==co and r['fresh']==fresh]
        expected={r['id'] for r in os if r['owner']>=0 and r['high']!=15}
        assert len(os)==sum(r['offered'] for r in cs)==len({r['id'] for r in os})
        for pol in (0,1):
            rs=[r for r in cases if r['co']==co and r['fresh']==fresh and r['policy']==pol]
            assert len(rs)==len(expected)==len({r['id'] for r in rs}) and {r['id'] for r in rs}==expected
            for r in rs:
                for k in ('old','new'):
                    assert len(r[k]['path'])==30 and len(set(r[k]['path']))==30 and sum(r[k]['all_tricks'])==10
            print('SUMMARY',json.dumps(dict(co=co,fresh=fresh,policy=pol,offered=len(os),
              allpass=sum(r['allpass'] for r in cs),misere=sum(r['misere'] for r in cs),
              all=detail(rs),changed=detail([r for r in rs if not r['equivalent']]),
              equivalent_only=detail([r for r in rs if r['equivalent'] and not r['identical']]),
              own_lead=detail([r for r in rs if r['owner']==r['leader']]),opponent_lead=detail([r for r in rs if r['owner']!=r['leader']]))),flush=True)
            for e in ('conditional3','automatic3'):
                worst=sorted(rs,key=lambda r:r['new'][e]-r['old'][e])[:3]
                print('WORST',json.dumps(dict(co=co,fresh=fresh,policy=pol,endpoint=e,cases=[dict(id=r['id'],old_bid=r['old_bid'],new_bid=r['new_bid'],old_tricks=r['old']['tricks'],new_tricks=r['new']['tricks'],old_dd=r['old']['dd'],new_dd=r['new']['dd'],old_whist=r['old']['whist'],new_whist=r['new']['whist'],gain=(r['new'][e]-r['old'][e])/3) for r in worst])),flush=True)
for a in audits:print('AUDIT',json.dumps(a),flush=True)
