"""Deal-level paired comparisons and held-out synthetic bid calibration.
No cross-configuration independence assumption; training split by seed."""
import csv, glob, math, statistics as st
from collections import defaultdict
rows=defaultdict(dict)
identity={}
for f in sorted(glob.glob("results/*.csv")):
    with open(f) as fp:
        for r in csv.DictReader(fp):
            pool,seed,d=int(r["pool"]),int(r["seed"]),int(r["deal"])
            ident=tuple(r[k] for k in ("leader","declarer","prebid","hand0","hand1","hand2","talon","discard","gap"))
            key=(pool,seed,d)
            assert identity.setdefault(key,ident)==ident
            cfg=(pool,r["exposure"],r["opponent"],int(r["budget"]),int(r["opp_budget"]))
            k=(seed,d,int(r["seat"]),r["policy"])
            assert k not in rows[cfg]; rows[cfg][k]=r
assert len(rows)==12, len(rows)
variants=("vote","zero","sochi","leningrad","exact","bid","play")
def moments(x):
    return st.mean(x),st.stdev(x)/math.sqrt(len(x))
def utility(t,penalty): return 10 if t==0 else -penalty*t
print("# Paired policy experiments (deal-level SE)")
print("| Pool | Defence | Opponent | Role | Policy | N | Zero % | Delta zero pp | SE pp | Sochi delta | SE | Leningrad delta | SE |")
print("|---:|---|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|")
for cfg,rs in sorted(rows.items()):
    deals=sorted({(s,d) for s,d,_,_ in rs})
    assert len(deals)==216 and len(rs)==216*3*len(variants)
    for role in ("declarer","defender"):
        for v in variants:
            z=[];dz=[];ds=[];dl=[]
            for s,d in deals:
                dec=int(rs[s,d,0,"vote"]["declarer"])
                seats=[dec] if role=="declarer" else [i for i in range(3) if i!=dec]
                a=[int(rs[s,d,i,v]["tricks"]) for i in seats]
                b=[int(rs[s,d,i,"vote"]["tricks"]) for i in seats]
                sign=1 if role=="declarer" else -1
                z.append(st.mean(t==0 for t in a))
                dz.append(sign*st.mean(int(t==0)-int(u==0) for t,u in zip(a,b)))
                ds.append(sign*st.mean(utility(t,10)-utility(u,10) for t,u in zip(a,b)))
                dl.append(sign*st.mean(utility(t,20)-utility(u,20) for t,u in zip(a,b)))
            a,b=moments(dz);c,d=moments(ds);e,f=moments(dl)
            print(f"| {cfg[0]} | {cfg[1]} | {cfg[2]} | {role} | {v} | {len(z)} | {100*st.mean(z):.2f} | {100*a:+.3f} | {100*b:.3f} | {c:+.3f} | {d:.3f} | {e:+.3f} | {f:.3f} |")
print("\n## Exact and inference diagnostics")
for cfg,rs in sorted(rows.items()):
    for v in ("sochi","exact","bid","play"):
        a=[r for r in rs.values() if r["policy"]==v]
        n=sum(int(r["decisions"]) for r in a)
        print(cfg,v,"decisions",n,"exact",sum(int(r["enumerated"]) for r in a),"fallback",sum(int(r["fallback"]) for r in a),"ESS per decision",sum(float(r["ess_sum"]) for r in a)/max(1,n),"decision ms",sum(float(r["ms"]) for r in a))
# Pool 1 is an unbiased candidate-hand population. Fit monotone success
# and expected score by rank gap on seed 0; evaluate on independent seed 1.
# No selection-pool leakage: fit/evaluate per exposure/opponent, on pool 1.
def pava(points):
    by_gap=defaultdict(list)
    for gap,y in points:by_gap[gap].append(y)
    blocks=[]
    for gap,ys in sorted(by_gap.items()):
        blocks.append([gap,gap,sum(ys),len(ys)])
        while len(blocks)>1 and blocks[-2][2]/blocks[-2][3]<blocks[-1][2]/blocks[-1][3]:
            a,b=blocks[-2:];blocks[-2:]=[[a[0],b[1],a[2]+b[2],a[3]+b[3]]]
    return blocks
def predict(b,g):
    for lo,hi,s,n in b:
        if g<=hi:return s/n
    return b[-1][2]/b[-1][3]
print("\n## Held-out bid calibration (unselected pool 1; synthetic candidates)")
for cfg,rs in sorted(rows.items()):
    if cfg[0]!=1:continue
    data=[(int(r["seed"]),int(r["gap"]),int(r["tricks"])) for r in rs.values() if r["policy"]=="sochi" and r["seat"]==r["declarer"]]
    seeds=sorted({s for s,g,t in data});assert len(seeds)==2
    train=[(g,t) for s,g,t in data if s==seeds[0]];test=[(g,t) for s,g,t in data if s==seeds[1]]
    prob=pava([(g,int(t==0)) for g,t in train]);score=pava([(g,utility(t,10)) for g,t in train])
    base=st.mean(t==0 for g,t in train)
    brier=st.mean((predict(prob,g)-int(t==0))**2 for g,t in test)
    null=st.mean((base-int(t==0))**2 for g,t in test)
    accepted=[t for g,t in test if predict(score,g)>0]
    print(cfg,"train",len(train),"test",len(test),"Brier",brier,"constant Brier",null,"accepted",len(accepted),"score per candidate",sum(utility(t,10) for t in accepted)/len(test),"all-bid score",st.mean(utility(t,10) for g,t in test))
    print("probability blocks",prob,"score blocks",score)
print("Calibration is exploratory: no comparison to best ordinary contract or auction/pass utility.")
