import json,sys,statistics as st,math
from pathlib import Path
lines=[s for p in sys.argv[1:] for s in Path(p).read_text().splitlines()]
def rows(tag):
    return [{k:(v if k=='prefix' else float(v) if k=='ms' else int(v)) for k,v in (t.split('=',1) for t in s.split()[1:])} for s in lines if s.startswith(tag+' ')]
H,W,C,O,A=map(rows,('A2_HAND','A2_WORLD','A2_CASE','A2_ORDER','A2_AUDIT'))
ids=[57,10,52,22,53,50,20,1]
assert len(H)==len(A)==8 and {r['id'] for r in H}=={r['id'] for r in A}==set(ids)
assert len(W)==96 and len({(r['id'],r['world']) for r in W})==96
h={r['id']:r for r in H};c={(r['id'],r['world'],r['co'],r['action']):r for r in C}
assert len(c)==len(C)==576
def emit(tag,x):print(tag,json.dumps(x,sort_keys=True),flush=True)
def stat(x,critical=2.200985):
    m=st.mean(x);se=st.stdev(x)/math.sqrt(len(x)) if len(x)>1 else None
    return dict(n=len(x),mean=m,ci95=[m-critical*se,m+critical*se] if se is not None else None,up=sum(v>0 for v in x),down=sum(v<0 for v in x),tied=sum(v==0 for v in x),worst=min(x),best=max(x))
def delta(r,p,k):return (r[k]-p[k])/3
for i in ids:
    for co in range(3):
        pairs=[(c[i,w,co,h[i]['cont']],c[i,w,co,-1]) for w in range(12)]
        for q,p in pairs:
            assert p['owner']!=0 and p['old3']==p['own3']
            for r in (q,p):
                if r['owner']!=0:assert r['own3']==r['old3']
                else:assert r['own3']==r['all3']
                if r['owner']==-1:assert r['old3']==r['all3']
        d={k:[delta(q,p,k) for q,p in pairs] for k in ('old3','own3','all3')}
        rescue=[a-b for a,b in zip(d['own3'],d['old3'])]
        opp=[a-b for a,b in zip(d['all3'],d['own3'])]
        for k in range(12):assert abs(d['old3'][k]+rescue[k]+opp[k]-d['all3'][k])<1e-8
        emit('A2_HAND_RESULT',dict(id=i,group=h[i]['group'],co=co,baseline=h[i]['baseline'],cont=h[i]['cont'],
          old=stat(d['old3']),own=stat(d['own3']),all=stat(d['all3']),own_declaration_effect=stat(rescue),opponent_declaration_effect=stat(opp),
          pass_raspas=sum(p['owner']<0 for q,p in pairs),continue_own=sum(q['owner']==0 for q,p in pairs),
          worst_worlds=[dict(world=w,old=d['old3'][w],own=d['own3'][w],all=d['all3'][w],old_bid=q['old_bid'],new_bid=q['new_bid'],old_tricks=q['old_tricks'],new_tricks=q['new_tricks']) for w,(q,p) in sorted(enumerate(pairs),key=lambda x:d['all3'][x[0]])[:3]]))
# Selected A1 diagnostics, not representative population. No pooled significance claims.
for group in range(3):
    ii=[i for i in ids if h[i]['group']==group]
    for co in range(3):
        def mean(k,i):return st.mean([delta(c[i,w,co,h[i]['cont']],c[i,w,co,-1],k) for w in range(12)])
        emit('A2_GROUP',dict(group=group,co=co,n=len(ii),old=st.mean([mean('old3',i) for i in ii]),own=st.mean([mean('own3',i) for i in ii]),all=st.mean([mean('all3',i) for i in ii])))
emit('A2_TOTAL',dict(hands=len(H),worlds=len(W),cases=len(C),orders=len(O),changed=sum((r['old_bid'],r['old_discard'])!=(r['new_bid'],r['new_discard']) for r in O),dd=sum(r['dd'] for r in O),selector_ms=sum(r['ms'] for r in O),**{k:sum(r[k] for r in A) for k in ('rejected','declaration_swaps','played_games','views','swaps','distinct','raspas_views')}))
print('A2_AGGREGATE_PASS')
