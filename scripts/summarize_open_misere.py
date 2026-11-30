"""Paired exposure effects: same starting holdings, same tested policies."""
import csv, itertools, json, pathlib
from summarize_long_misere import report, outcomes, moments
from summarize_selected_misere import validate
keys=("deal","leader","declarer","dd_zero","hand0","hand1","hand2","prebid","talon","discard","prebid_gaps","postdiscard_gaps")
ref={}
def read(p,n,pol,mode):
    rows=[]
    for sh in range(4):
        f=pathlib.Path(f"results/p{p}-n{n}-{pol}-{mode}-s{sh}")
        meta=json.loads(f.with_suffix(".json").read_text())
        assert (meta["cards"],meta["samples"],meta["opponent_samples"],meta["opponent_policy"],meta["defence"],meta["selection_pool"],meta["deals"],meta["seed"])==(10,n,n,pol,mode,p,108,2026130200+100*p+sh)
        with f.with_suffix(".csv").open(newline="") as fp: rr=list(csv.DictReader(fp))
        assert len(rr)==108
        for i,r in enumerate(rr): validate(r,i)
        ident=[tuple(r[k] for k in keys) for r in rr]
        assert ref.setdefault((p,sh),ident)==ident,"mismatched starting deals"
        assert sum(int(r["dd_zero"]) for r in rr)==meta["dd_zero_deals"]
        rows+=rr
    return rows
print("# Matched closed vs open misere (nominal SE, deal-level pairing)")
print("| Pool | Samples | Opponent | Role | Tested policy | N | Closed zero % | Open zero % | Open minus closed pp | SE pp | Open minus closed tricks | SE tricks |")
print("|---:|---:|---|---|---|---:|---:|---:|---:|---:|---:|---:|")
policy_rows=[]
for p,n,pol in itertools.product((16,64),(32,128),("vote","zero")):
    c=read(p,n,pol,"closed");o=read(p,n,pol,"open")
    for role,policy in itertools.product(("declarer","defender"),("vote","mean","zero")):
        a=[outcomes(r,role,policy) for r in c];b=[outcomes(r,role,policy) for r in o]
        dz=moments([v[1]-u[1] for u,v in zip(a,b)]);dt=moments([v[0]-u[0] for u,v in zip(a,b)])
        print(f"| {p} | {n} | {pol} | {role} | {policy} | {len(c)} | {100*moments([x[1] for x in a])['mean']:.2f} | {100*moments([x[1] for x in b])['mean']:.2f} | {100*dz['mean']:+.3f} | {100*dz['se']:.3f} | {dt['mean']:+.4f} | {dt['se']:.4f} |")
    for mode,rows in (("closed",c),("open",o)):
        for role in ("declarer","defender"):
            z=report(rows,role,"zero")
            d=z["vs_vote_zero"]
            policy_rows.append(f"| {p} | {n} | {pol} | {mode} | {role} | {100*d['mean']:+.3f} | {100*d['se']:.3f} | {z['vs_vote_tricks']['mean']:+.4f} |")
print("\n## Zero-policy advantage over voting within exposure mode")
print("| Pool | Samples | Opponent | Defence | Role | Signed improvement pp | SE pp | Signed tricks |")
print("|---:|---:|---|---|---|---:|---:|---:|")
print("\n".join(policy_rows))
