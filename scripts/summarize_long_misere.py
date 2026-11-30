"""Aggregate raw per-deal results; never average shard standard errors."""
import argparse
import csv
import json
import math
import os
import pathlib
import statistics

CARDS = (8, 9, 10)
BUDGETS = (8, 32, 128)
POLICIES = ("vote", "mean", "zero")
SHARDS = range(20)

def moments(xs):
    n = len(xs)
    mean = statistics.mean(xs) if n else None
    se = statistics.stdev(xs) / math.sqrt(n) if n > 1 else None
    return {"n": n, "mean": mean, "se": se,
            "ci95": [mean - 1.96 * se, mean + 1.96 * se] if se is not None else None}

def outcomes(row, role, policy):
    d = int(row["declarer"])
    seats = [d] if role == "declarer" else [s for s in range(3) if s != d]
    t = [int(row[f"seat{s}_{policy}"]) for s in seats]
    return statistics.mean(t), statistics.mean([int(x == 0) for x in t])

def report(rows, role, policy):
    a = [outcomes(r, role, policy) for r in rows]
    b = [outcomes(r, role, "vote") for r in rows]
    m = [outcomes(r, role, "mean") for r in rows]
    sign = 1 if role == "declarer" else -1
    return {
        "tricks": moments([t for t,z in a]),
        "zero_rate": moments([z for t,z in a]),
        "vs_vote_zero": moments([sign*(z-bz) for (t,z),(bt,bz) in zip(a,b)]),
        "vs_vote_tricks": moments([-sign*(t-bt) for (t,z),(bt,bz) in zip(a,b)]),
        "vs_mean_zero": moments([sign*(z-mz) for (t,z),(mt,mz) in zip(a,m)]),
        "vs_mean_tricks": moments([-sign*(t-mt) for (t,z),(mt,mz) in zip(a,m)]),
    }

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=pathlib.Path, default=pathlib.Path("results"))
    parser.add_argument("--deals-per-shard", type=int, required=True)
    parser.add_argument("--base-seed", type=int, required=True)
    args = parser.parse_args()
    data = {}
    missing = []
    for c in CARDS:
        for n in BUDGETS:
            for sh in SHARDS:
                stem = args.results / f"c{c}-n{n}-s{sh}"
                if not stem.with_suffix(".csv").exists() or not stem.with_suffix(".json").exists():
                    missing.append(stem.name)
                    continue
                meta = json.loads(stem.with_suffix(".json").read_text())
                with stem.with_suffix(".csv").open(newline="") as f:
                    rows = list(csv.DictReader(f))
                seed = args.base_seed + 100*c + sh
                assert (meta["cards"],meta["samples"],meta["seed"],meta["opponent_samples"],meta["deals"]) == (c,n,seed,8,args.deals_per_shard)
                assert len(rows) == args.deals_per_shard
                for i,r in enumerate(rows):
                    assert int(r["deal"]) == i
                    assert int(r["leader"]) == i%3 and int(r["declarer"]) == (i//3)%3
                    assert r["dd_zero"] in ("0","1")
                    hands = [int(r[f"hand{s}"]) for s in range(3)]
                    assert all(0 <= h < 2**32 and h.bit_count()==c for h in hands)
                    assert not (hands[0]&hands[1] or hands[0]&hands[2] or hands[1]&hands[2])
                    assert all(0<=int(r[f"seat{s}_{p}"])<=c for s in range(3) for p in POLICIES)
                assert sum(int(r["dd_zero"]) for r in rows)==meta["dd_zero_deals"]
                data[c,n,sh] = rows
    # Compare card identities, seat assignment and offline feasibility across budgets.
    keys = ("deal","leader","declarer","dd_zero","hand0","hand1","hand2")
    for c in CARDS:
        for sh in SHARDS:
            groups = [data[c,n,sh] for n in BUDGETS if (c,n,sh) in data]
            for a,b in zip(groups,groups[1:]):
                assert all(tuple(x[k] for k in keys)==tuple(y[k] for k in keys) for x,y in zip(a,b)), "mismatched deals"
    result = {"expected_shards":len(CARDS)*len(BUDGETS)*len(SHARDS), "completed_shards":len(data), "missing":missing, "strata":[], "budget_comparisons":[]}
    lines = ["# Long-hand misère study", "", f"Completed shards: {len(data)}/{result['expected_shards']}.",
             "Raw zero rate is declarer success. Positive deltas favor the tested player. Nominal 95% CIs, no multiplicity correction. Partial strata are flagged by N.",
             "", "| Cards | Samples | Deals | DD zero feasible | Role | Policy | Zero rate | Delta vs voting (pp, SE) | Delta signed tricks vs vote |",
             "|---:|---:|---:|---:|---|---|---:|---:|---:|"]
    for c in CARDS:
        for n in BUDGETS:
            rows = [r for sh in SHARDS for r in data.get((c,n,sh),[])]
            if not rows: continue
            feasible = sum(int(r["dd_zero"]) for r in rows)
            group = {"cards":c,"samples":n,"deals":len(rows),"dd_zero_deals":feasible,"groups":{}}
            for label,subset in (("all",rows),("dd_zero_possible",[r for r in rows if r["dd_zero"]=="1"]),("dd_zero_impossible",[r for r in rows if r["dd_zero"]=="0"])):
                group["groups"][label] = {}
                for role in ("declarer","defender"):
                    group["groups"][label][role] = {}
                    for p in POLICIES:
                        q=report(subset,role,p)
                        group["groups"][label][role][p]=q
                        if label=="all":
                            z=q["vs_vote_zero"]
                            se="NA" if z["se"] is None else f'{100*z["se"]:.3f}'
                            lines.append(f'| {c} | {n} | {len(rows)} | {feasible} | {role} | {p} | {100*q["zero_rate"]["mean"]:.2f}% | {100*z["mean"]:+.3f} ({se}) | {q["vs_vote_tricks"]["mean"]:+.5f} |')
            result["strata"].append(group)
    # Pair budget effects by identical deal and role, including only complete matched shards.
    lines += ["", "## Budget effect: same policy vs 8 samples", "",
              "| Cards | Budget | Matched deals | Role | Policy | Signed zero delta (pp) | SE (pp) |",
              "|---:|---:|---:|---|---|---:|---:|"]
    for c in CARDS:
        for n in (32,128):
            pairs=[(a,b) for sh in SHARDS if (c,8,sh) in data and (c,n,sh) in data for a,b in zip(data[c,8,sh],data[c,n,sh])]
            if not pairs: continue
            for role in ("declarer","defender"):
                sign=1 if role=="declarer" else -1
                for p in POLICIES:
                    diffs=[(outcomes(a,role,p),outcomes(b,role,p)) for a,b in pairs]
                    z=moments([sign*(b[1]-a[1]) for a,b in diffs])
                    t=moments([-sign*(b[0]-a[0]) for a,b in diffs])
                    result["budget_comparisons"].append({"cards":c,"samples":n,"reference_samples":8,"role":role,"policy":p,"zero_delta":z,"trick_delta":t})
                    se="NA" if z["se"] is None else f'{100*z["se"]:.3f}'
                    lines.append(f'| {c} | {n} | {len(pairs)} | {role} | {p} | {100*z["mean"]:+.3f} | {se} |')
    if missing: lines += ["","Missing shards: "+", ".join(missing)]
    pathlib.Path("long-misere-summary.json").write_text(json.dumps(result,indent=2)+"\n")
    md="\n".join(lines)+"\n"
    pathlib.Path("long-misere-summary.md").write_text(md)
    if os.getenv("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"],"a") as f: f.write(md)
    print(md)

if __name__=="__main__":
    main()
