import json,sys,statistics as st,math
from pathlib import Path
lines=[s for p in sys.argv[1:] for s in Path(p).read_text().splitlines()]
def rows(tag):return [{k:(float(v) if k.endswith('_ms') else int(v)) for k,v in (t.split('=',1) for t in s.split()[1:])} for s in lines if s.startswith(tag+' ')]
H,W,C,O,A=map(rows,('B_HAND','B_WORLD','B_CASE','B_ORDER','B_AUDIT'))
assert len(H)==len(A)==39 and len({r['key'] for r in H})==39 and len({r['own'] for r in H})==39
assert len(W)==180 and len({(r['key'],r['world']) for r in W})==180
h={r['key']:r for r in H};c={(r['key'],r['world'],r['co'],r['action']):r for r in C}
assert len(c)==len(C)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a,critical=1.96):
    m=st.mean(a);se=st.stdev(a)/math.sqrt(len(a)) if len(a)>1 else None
    return dict(n=len(a),mean=m,ci95=[m-critical*se,m+critical*se] if se is not None else None,up=sum(x>0 for x in a),down=sum(x<0 for x in a),tied=sum(x==0 for x in a),worst=min(a),best=max(a))
keys=('old3','full3','cheap3','own_full3','own_cheap3')
for i,r in h.items():
    for co in range(3):
        for w in range(r['n']):
            for a in {-1,r['cont'],r['baseline']}:
                q=c[i,w,co,a]
                if q['owner']==-1:assert len({q[k] for k in keys})==1
                if q['owner']!=0:assert q['old3']==q['own_full3']==q['own_cheap3']
                else:assert q['full3']==q['own_full3'] and q['cheap3']==q['own_cheap3']
# Exact A2 replay gates on original 12 worlds, old and full symmetric
# integer sum of score3 differences. Values extracted from A2 actual logs.
expected={110:[(-7432,-2588),(-9607,-3399),(-17344,-7736)],122:[(1392,-24),(1342,-152),(2252,-144)],152:[(-7586,978),(-9725,725),(-16412,240)]}
for i,targets in expected.items():
    for co,(old,full) in enumerate(targets):
        v=h[i];pairs=[(c[i,w,co,v['cont']],c[i,w,co,-1]) for w in range(v['n'])]
        actual=tuple(sum(q[k]-p[k] for q,p in pairs) for k in ('old3','full3'))
        assert actual==(old,full),(i,co,actual,(old,full))
        emit('B_REGRESSION',dict(key=i,co=co,old=old/36,full=full/36,cheap=sum(q['cheap3']-p['cheap3'] for q,p in pairs)/36))
for cohort in (0,1):
    ids=[i for i in h if h[i]['cohort']==cohort];assert len(ids)==(24 if cohort==0 else 12)
    critical=2.06866 if cohort==0 else 2.200985
    for co in range(3):
        for which in ('cont','baseline'):
            ds={k:[] for k in keys};diff=[];down=0;worst=0;own_down=0;own_n=0
            for i in ids:
                r=h[i];pairs=[(c[i,w,co,r[which]],c[i,w,co,-1]) for w in range(r['n'])]
                d={k:[(q[k]-p[k])/3 for q,p in pairs] for k in keys}
                for k in keys:ds[k].append(st.mean(d[k]))
                x=[a-b for a,b in zip(d['cheap3'],d['full3'])];diff.append(st.mean(x));down+=sum(v<0 for v in x);worst=min(worst,*x)
                for q,p in pairs:
                    if q['owner']==0:
                        own_n+=1;own_down+=q['cheap3']<q['full3']
            emit('B_SUMMARY',dict(cohort=cohort,co=co,which=which,**{k:stats(v,critical) for k,v in ds.items()},
                 cheap_minus_full=stats(diff,critical),world_down=down,world_n=sum(h[i]['n'] for i in ids),world_worst=worst,
                 own_declaration_down=own_down,own_declaration_n=own_n))
for cohort in (0,1,2):
    o=[r for r in O if h[r['key']]['cohort']==cohort and r['floor']!=15]
    emit('B_COST',dict(cohort=cohort,orders=len(o),escalated=sum(r['escalated'] for r in o),equal=sum((r['full_bid'],r['full_discard'])==(r['cheap_bid'],r['cheap_discard']) for r in o),
      full_dd=sum(r['full_dd'] for r in o),cheap_dd=sum(r['cheap_dd'] for r in o),full_ms=sum(r['full_ms'] for r in o),cheap_ms=sum(r['cheap_ms'] for r in o),
      full_median_ms=st.median(r['full_ms'] for r in o),cheap_median_ms=st.median(r['cheap_ms'] for r in o)))
emit('B_TOTAL',dict(hands=len(H),worlds=len(W),cases=len(C),orders=len(O),**{k:sum(r[k] for r in A) for k in ('rejected','declaration_swaps','played_games','views','swaps','distinct','raspas_views')}))
print('A2B_AGGREGATE_PASS')
