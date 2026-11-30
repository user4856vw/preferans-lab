"""Paired pilot summary, validating each matched starting deal."""
import csv, itertools, pathlib
from summarize_long_misere import report
from summarize_selected_misere import validate
print("| Pool | Tested samples | Opponent samples | Opponent policy | Deals | Vote zero | Zero policy zero | Delta pp | SE pp | Signed tricks |")
print("|---:|---:|---:|---|---:|---:|---:|---:|---:|---:|")
keys=("deal","leader","declarer","dd_zero","hand0","hand1","hand2","prebid","talon","discard","prebid_gaps","postdiscard_gaps")
ref={}
for p,n,o,pol in itertools.product((16,64),(32,128),(8,32,128),("vote","zero")):
    rows=[]
    for sh in range(2):
        f=pathlib.Path(f"results/p{p}-n{n}-o{o}-{pol}-s{sh}.csv")
        with f.open(newline="") as fp: rr=list(csv.DictReader(fp))
        assert len(rr)==108
        for i,r in enumerate(rr): validate(r,i)
        ident=[tuple(r[k] for k in keys) for r in rr]
        assert ref.setdefault((p,sh),ident)==ident,"mismatched starting deals"
        rows+=rr
    v=report(rows,"declarer","vote");z=report(rows,"declarer","zero");d=z["vs_vote_zero"]
    print(f"| {p} | {n} | {o} | {pol} | {len(rows)} | {100*v['zero_rate']['mean']:.2f}% | {100*z['zero_rate']['mean']:.2f}% | {100*d['mean']:+.3f} | {100*d['se']:.3f} | {z['vs_vote_tricks']['mean']:+.4f} |")
