# Aggregate exact matched differences, independent holding is sampling unit.
import sys,math,statistics as st,json
from pathlib import Path
def parse(tag):
    rows=[]
    for p in sys.argv[1:]:
        for line in Path(p).read_text().splitlines():
            if line.startswith(tag+' '):
                d=dict(x.split('=',1) for x in line.split()[1:])
                rows.append({k:(v if k in ('prefix','arms') else int(v)) for k,v in d.items()})
    return rows
H=parse('A_HAND');W=parse('A_WORLD');C=parse('A_CASE');A=parse('A_AUDIT')
assert len(H)==60 and len({r['id'] for r in H})==60 and len({r['own'] for r in H})==60
assert len(W)==720 and len({(r['id'],r['world']) for r in W})==720
assert len(A)==6 and sum(r['accepted'] for r in A)==720
h={r['id']:r for r in H}
case={(r['id'],r['world'],r['budget'],r['co'],r['action']):r for r in C}
assert len(case)==len(C)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
    if not a:return {'n':0}
    m=st.mean(a);se=st.stdev(a)/math.sqrt(len(a)) if len(a)>1 else None
    return dict(n=len(a),mean=m,ci95_normal=[m-1.96*se,m+1.96*se] if se is not None else None,up=sum(x>0 for x in a),down=sum(x<0 for x in a),tied=sum(x==0 for x in a),worst=min(a),best=max(a))
def arms(r):return [int(x) for x in r['arms'].split(',') if x]
for r in H:
    i=r['id'];aa=arms(r)
    assert -1 in aa and r['baseline'] in aa
    for co in range(3):
        for w in range(12):
            assert all((i,w,4,co,a) in case for a in aa)
        if i%5==0:assert all((i,0,16,co,a) in case for a in aa)
    assert len([x for x in W if x['id']==i])==12
for r in C:assert r['score3']+r['other1_3']+r['other2_3']==0
# No hindsight maximization. Cheapest legal ordinary continuation
# versus pass is fixed from the public view (other arms diagnostic).
def primary(r):return min(a for a in arms(r) if a>=0 and a!=15)
def summary(ids,co,budget,which):
    ds=[];world=[];branches={};groups={}
    for i in ids:
        a=primary(h[i]) if which=='continue' else h[i]['baseline']
        ws=range(12) if budget==4 else [0]
        v=[]
        for w in ws:
            b=case[i,w,budget,co,-1];q=case[i,w,budget,co,a]
            g=(q['score3']-b['score3'])/3
            v.append(g);world.append(g)
            for tag,z in [('pass',b),('action',q)]:
                kind='raspas' if z['owner']<0 else 'own' if z['owner']==0 else 'opponent'
                branches[tag+'_'+kind]=branches.get(tag+'_'+kind,0)+1
        ds.append(st.mean(v));groups[i]=st.mean(v)
    return dict(holding=stats(ds),world_down=sum(x<0 for x in world),world_n=len(world),world_worst=min(world) if world else None,branches=branches,
      worst_hands=sorted(groups.items(),key=lambda x:x[1])[:5])
for cohort in (0,1):
    ids=[i for i in h if h[i]['stratum']==cohort]
    for co in range(3):
        for which in ('continue','baseline'):
            emit('A_SUMMARY',dict(cohort=cohort,co=co,which=which,**summary(ids,co,4,which)))
        for first in range(3):
            emit('A_SEAT',dict(cohort=cohort,co=co,first=first,**summary([i for i in ids if h[i]['first']==first],co,4,'continue')))
        for floor in (0,5):
            emit('A_FLOOR',dict(cohort=cohort,co=co,floor=floor,**summary([i for i in ids if h[i]['floor']==floor],co,4,'continue')))
        # Same holdout world, different tactical sampling budget.
        ss=[i for i in ids if i%5==0]
        for budget in (4,16):
            vals=[]
            for i in ss:
                a=primary(h[i]);vals.append((case[i,0,budget,co,a]['score3']-case[i,0,budget,co,-1]['score3'])/3)
            emit('A_SENSITIVITY',dict(cohort=cohort,co=co,budget=budget,**stats(vals)))
# Report each higher legal action relative to pass, but don't choose on holdout.
for co in range(3):
    for i in sorted(h):
        for a in arms(h[i]):
            if a==-1:continue
            ds=[(case[i,w,4,co,a]['score3']-case[i,w,4,co,-1]['score3'])/3 for w in range(12)]
            emit('A_HAND_RESULT',dict(id=i,co=co,action=a,baseline=h[i]['baseline'],**stats(ds)))
emit('A_TOTAL',dict(hands=len(H),worlds=len(W),cases=len(C),**{k:sum(r[k] for r in A) for k in ('rejected','repeated_pickups','views','swaps','distinct','raspas_views','view_checks','played_games')}))
print('AUCTION_AGGREGATE_PASS')
