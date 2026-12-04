import json,sys,math,statistics
from pathlib import Path
p=Path(sys.argv[1]); data={}
for line in (p/'search.log').read_text().splitlines():
    k,_,v=line.partition(' ')
    data.setdefault(k,[]).append(json.loads(v))
plans={(r['cohort'],r['talon']):r for r in data['PLAN']}
assert len(plans)==len(data['PLAN'])
groups={}
for r in data['TEST']: groups.setdefault((r['cohort'],r['talon']),[]).append(r)
assert groups.keys()==plans.keys()
assert all(len(rs)==4 and len(set([r['third'] for r in rs]+plans[key]['training']))==8 for key,rs in groups.items())
assert len([k for k in plans if k[0]==0])==231
assert data['POPULATION'][0]['allocations']==42678636
def estimate(z,fn):
    W=sum(plans[k]['weight'] for k,rs in z)
    means=[]; var=0; m=0
    for k,rs in z:
        a=plans[k]['weight']/W; v=[fn(r) for r in rs]
        m+=a*statistics.mean(v);var+=a*a*statistics.variance(v)/len(v)
    half=1.96*math.sqrt(var)
    return dict(mean=m,approx_normal95=[m-half,m+half])
result=[]
for co in range(2):
    z=[(k,rs) for k,rs in groups.items() if k[0]==co]
    W=sum(plans[k]['weight'] for k,rs in z)
    pop=data['POPULATION'][co];assert W==pop['allocations']
    good=pop['useful']/W
    print('COHORT',json.dumps(dict(cohort=co,strata=len(z),heldout=len(z)*4,weight=W,useful_exact=good)),flush=True)
    for conv in range(3):
        def t(r):return r['outcomes'][conv][0]
        def delta(r,model):
            n,win,ps,over=r['outcomes'][conv]
            return ((win if model=='always_pass' or (model=='production' and r['response']==-1) else over)-ps)/3
        def v(fn):return estimate(z,fn)['mean']
        row=dict(cohort=co,convention=conv,success=estimate(z,lambda r:int(t(r)>=6)),useful_but_failed=v(lambda r:int(r['useful'] and t(r)<6)),not_useful_but_made=v(lambda r:int(not r['useful'] and t(r)>=6)),opponent_overcall_rate=v(lambda r:int(r['response']==3)),pass_score=v(lambda r:r['outcomes'][conv][2]/3),win_bid_score=v(lambda r:r['outcomes'][conv][1]/3))
        row['models']={}
        for model in ('always_pass','production','always_overcall'):
            row['models'][model]=dict(delta=estimate(z,lambda r:delta(r,model)),negative=v(lambda r:int(delta(r,model)<0)),tie=v(lambda r:int(delta(r,model)==0)),worst=min(delta(r,model) for k,rs in z for r in rs))
        print('PAIRED',json.dumps(row),flush=True);result.append(row)
(p/'summary.json').write_text(json.dumps(dict(metadata=data['POPULATION'],historical=data['HISTORICAL'],fixtures=data['FIXTURE'],results=result),indent=2))
print('AK-B-001 BOUNDED PILOT COMPLETED',flush=True)
