"""Aggregate selected-misere raw paired outcomes; fail on mismatched deals."""
import argparse,csv,json,pathlib,os
from summarize_long_misere import report,outcomes,moments,POLICIES
POOLS=(1,16,64)
BUDGETS=(8,32,128)
SHARDS=range(12)
FULL=(1<<32)-1
def gaps(h,opp):
    return sum(bool(opp & (1<<j)) for i in range(32) if h & (1<<i) for j in range(i+1,8*(i//8+1)))
def validate(r,i):
    h=[int(r[f"hand{s}"]) for s in range(3)]
    p,t,d=(int(r[x]) for x in ("prebid","talon","discard"))
    seat=int(r["declarer"])
    assert int(r["deal"])==i and int(r["leader"])==i%3 and seat==(i//3)%3
    assert r["dd_zero"] in ("0","1")
    assert all(0<=x<=FULL for x in [*h,p,t,d])
    assert [x.bit_count() for x in h]==[10,10,10]
    assert p.bit_count()==10 and t.bit_count()==d.bit_count()==2 and not p&t
    assert not d&~(p|t) and h[seat]==((p|t)&~d)
    assert not(h[0]&h[1] or h[0]&h[2] or h[1]&h[2] or (h[0]|h[1]|h[2])&d)
    assert h[0]|h[1]|h[2]|d==FULL
    assert int(r["prebid_gaps"])==gaps(p,FULL^p)
    assert int(r["postdiscard_gaps"])==gaps(h[seat],FULL^(p|t))
    assert all(0<=int(r[f"seat{s}_{pol}"])<=10 for s in range(3) for pol in POLICIES)
def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument("--results",type=pathlib.Path,default=pathlib.Path("results"))
    a.add_argument("--deals-per-shard",type=int,required=True)
    a.add_argument("--base-seed",type=int,required=True)
    args=a.parse_args()
    data={};missing=[]
    for p in POOLS:
        for n in BUDGETS:
            for sh in SHARDS:
                stem=args.results/f"p{p}-n{n}-s{sh}"
                if not stem.with_suffix(".csv").exists() or not stem.with_suffix(".json").exists():
                    missing.append(stem.name);continue
                meta=json.loads(stem.with_suffix(".json").read_text())
                with stem.with_suffix(".csv").open(newline="") as f: rows=list(csv.DictReader(f))
                assert (meta["cards"],meta["samples"],meta["seed"],meta["opponent_samples"],meta["deals"],meta["selection_pool"])==(10,n,args.base_seed+100*p+sh,8,args.deals_per_shard,p)
                assert len(rows)==args.deals_per_shard
                for i,r in enumerate(rows): validate(r,i)
                assert sum(int(r["dd_zero"]) for r in rows)==meta["dd_zero_deals"]
                data[p,n,sh]=rows
    keys=("deal","leader","declarer","dd_zero","hand0","hand1","hand2","prebid","talon","discard","prebid_gaps","postdiscard_gaps")
    for p in POOLS:
        for sh in SHARDS:
            groups=[data[p,n,sh] for n in BUDGETS if (p,n,sh) in data]
            for a,b in zip(groups,groups[1:]):
                assert all(tuple(x[k] for k in keys)==tuple(y[k] for k in keys) for x,y in zip(a,b)), "mismatched deals"
    result={"completed_shards":len(data),"expected_shards":108,"missing":missing,"strata":[],"budget_comparisons":[]}
    lines=["# Selected ten-card misère study","",f"Completed shards: {len(data)}/108. Pool 1 is unselected prebid control.","",
           "Closed-card variant; raw zero rate is declarer success. Signed deltas favor tested player. Nominal SEs; repeated budgets are paired, not independent.","",
           "| Pool | Samples | Deals | DD zero feasible | Prebid gaps | Post-discard gaps | Role | Policy | Zero rate | Delta zero vs vote (pp, SE) | Signed tricks vs vote |",
           "|---:|---:|---:|---:|---:|---:|---|---|---:|---:|---:|"]
    for p in POOLS:
        for n in BUDGETS:
            rows=[r for sh in SHARDS for r in data.get((p,n,sh),[])]
            if not rows:continue
            g={"pool":p,"samples":n,"deals":len(rows),"dd_zero_deals":sum(int(r["dd_zero"]) for r in rows),"prebid_gaps":moments([int(r["prebid_gaps"]) for r in rows]),"postdiscard_gaps":moments([int(r["postdiscard_gaps"]) for r in rows]),"groups":{}}
            for label,subset in (("all",rows),("dd_zero_possible",[r for r in rows if r["dd_zero"]=="1"]),("dd_zero_impossible",[r for r in rows if r["dd_zero"]=="0"])):
                g["groups"][label]={}
                for role in ("declarer","defender"):
                    g["groups"][label][role]={}
                    for pol in POLICIES:
                        q=report(subset,role,pol);g["groups"][label][role][pol]=q
                        if label=="all":
                            z=q["vs_vote_zero"];se="NA" if z["se"] is None else f'{100*z["se"]:.3f}'
                            lines.append(f'| {p} | {n} | {len(rows)} | {g["dd_zero_deals"]} | {g["prebid_gaps"]["mean"]:.2f} | {g["postdiscard_gaps"]["mean"]:.2f} | {role} | {pol} | {100*q["zero_rate"]["mean"]:.2f}% | {100*z["mean"]:+.3f} ({se}) | {q["vs_vote_tricks"]["mean"]:+.5f} |')
            result["strata"].append(g)
    lines += ["","## Sample budget effects (matched deals)","","| Pool | Samples vs 8 | Matched deals | Role | Policy | Signed zero delta (pp) | SE (pp) |","|---:|---:|---:|---|---|---:|---:|"]
    for p in POOLS:
        for n in (32,128):
            pairs=[(a,b) for sh in SHARDS if (p,8,sh) in data and (p,n,sh) in data for a,b in zip(data[p,8,sh],data[p,n,sh])]
            if not pairs:continue
            for role in ("declarer","defender"):
                sign=1 if role=="declarer" else -1
                for pol in POLICIES:
                    diffs=[(outcomes(a,role,pol),outcomes(b,role,pol)) for a,b in pairs]
                    z=moments([sign*(b[1]-a[1]) for a,b in diffs]);t=moments([-sign*(b[0]-a[0]) for a,b in diffs])
                    result["budget_comparisons"].append({"pool":p,"samples":n,"role":role,"policy":pol,"zero_delta":z,"trick_delta":t})
                    se="NA" if z["se"] is None else f'{100*z["se"]:.3f}'
                    lines.append(f'| {p} | {n} | {len(pairs)} | {role} | {pol} | {100*z["mean"]:+.3f} | {se} |')
    if missing:lines+=["","Missing shards: "+", ".join(missing)]
    pathlib.Path("selected-misere-summary.json").write_text(json.dumps(result,indent=2)+"\n")
    md="\n".join(lines)+"\n";pathlib.Path("selected-misere-summary.md").write_text(md)
    if os.getenv("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"],"a") as f:f.write(md)
    print(md)
if __name__=="__main__":main()
