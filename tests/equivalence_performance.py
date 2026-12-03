#!/usr/bin/env python3
"""Same runner, frozen production baseline, identical inputs and sample prefixes."""
import csv, json, random, statistics, subprocess, sys
from pathlib import Path
out=Path(sys.argv[3]);out.mkdir(parents=True,exist_ok=True)
rng=random.Random(2026120307)
# 4 independently seeded full deals per contract mode; two positions per deal.
cases=[]
for mode in range(6):
    for i in range(4):
        deal=rng.randrange(1,2**62)
        leader=(i+mode)%3;decl=(i+2*mode+1)%3
        for ply in (0,13):
            cases.append(dict(deal=deal,mode=mode,leader=leader,decl=decl,ply=ply,seed=rng.randrange(1,2**62)))
rng.shuffle(cases)
procs=[subprocess.Popen([p],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1) for p in sys.argv[1:3]]
def request(idx,c,budget,kind):
    p=procs[idx]
    p.stdin.write(f"{c['deal']} {c['mode']} {c['leader']} {c['decl']} {c['ply']} {budget} {c['seed']} {kind}\n");p.stdin.flush()
    line=p.stdout.readline()
    if not line: raise RuntimeError(f"driver {idx} terminated: {p.poll()}")
    return json.loads(line)
def same_input(a,b):
    for key in ('support','own','unseen','actor','taken','path'):
        assert a[key]==b[key],(key,a,b)
def same_result(a,b):
    for key in ('samples','exact','selected','estimates'):
        assert a[key]==b[key],(key,a,b)
rows=[]
def pair(c,budget,kind):
    order=(0,1) if len(rows)%2==0 else (1,0)
    z=[None,None]
    for i in order:z[i]=request(i,c,budget,kind)
    a,b=z;same_input(a,b)
    if kind=='F':same_result(a,b)
    else:
        assert b['samples']<=a['samples'],(c,a,b)
        if a['samples']==b['samples']:
            for key in ('selected','estimates'):assert a[key]==b[key],(key,a,b)
        else:
            # Verify the early answer at the identical sample prefix using the
            # original engine, outside the paired timing.
            prefix=request(0,c,b['samples'],'S')
            for key in ('selected','estimates'):assert prefix[key]==b[key],(key,prefix,b)
    row=dict(c,budget=budget,kind=kind,order='AB' if order==(0,1) else 'BA',old=a,new=b)
    rows.append(row)
    with (out/'pairs.jsonl').open('a') as f:f.write(json.dumps(row)+'\n')
    print(f"{kind} mode={c['mode']} deal={c['deal']} ply={c['ply']} budget={budget} cpu_ms={a['cpu_ms']:.3f}/{b['cpu_ms']:.3f} samples={a['samples']}/{b['samples']} requests={a['solves']+a['hits']}/{b['solves']+b['hits']}",flush=True)
    return row
try:
    for c in cases:
        for budget in (8,32,128,512):pair(c,budget,'F')
        pair(c,512,'A')
finally:
    for p in procs:
        p.stdin.close()
        if p.wait()!=0:raise RuntimeError('driver failed')
# Cluster bootstrap: resample distinct deals within each mode, keeping both
# phases together. Ratio of sums is total workload savings, not mean ratios.
def metrics(group):
    def total(which,field,rr):
        if field=='requests':return sum(r[which]['solves']+r[which]['hits'] for r in rr)
        return sum(r[which][field] for r in rr)
    def saving(rr,field):
        a=total('old',field,rr);b=total('new',field,rr)
        return 100*(1-b/a) if a else None
    clusters={}
    for r in group:clusters.setdefault(r['mode'],{}).setdefault(r['deal'],[]).append(r)
    boots=[];g=random.Random(772026)
    for _ in range(2000):
        sampled=[]
        for m in sorted(clusters):
            units=list(clusters[m].values())
            for i in range(len(units)):sampled+=g.choice(units)
        val=saving(sampled,'cpu_ms')
        if val is not None:boots.append(val)
    boots.sort()
    deltas=[r['new']['cpu_ms']-r['old']['cpu_ms'] for r in group]
    return dict(pairs=len(group),deals=sum(len(v) for v in clusters.values()),
        cpu_old_ms=total('old','cpu_ms',group),cpu_new_ms=total('new','cpu_ms',group),
        cpu_saving_pct=saving(group,'cpu_ms'),cpu_ci95=[boots[int(.025*len(boots))],boots[min(len(boots)-1,int(.975*len(boots)))]] if boots else None,
        wall_saving_pct=saving(group,'wall_ms'),request_saving_pct=saving(group,'requests'),solve_saving_pct=saving(group,'solves'),
        samples_old=total('old','samples',group),samples_new=total('new','samples',group),
        cpu_slower_pairs=sum(d>0 for d in deltas),median_cpu_delta_ms=statistics.median(deltas),
        worst_cpu_delta_ms=max(deltas),changed_choices=sum(r['old']['selected']!=r['new']['selected'] for r in group),
        certified_old=sum(r['old']['certified'] for r in group),certified_new=sum(r['new']['certified'] for r in group))
summary={}
for kind in ('F','A'):
    for budget in ((8,32,128,512) if kind=='F' else (512,)):
        group=[r for r in rows if r['kind']==kind and r['budget']==budget]
        key=f'{kind}{budget}';summary[key]={'all':metrics(group)}
        for ply in (0,13):summary[key][f'ply{ply}']=metrics([r for r in group if r['ply']==ply])
        for mode in range(6):summary[key][f'mode{mode}']=metrics([r for r in group if r['mode']==mode])
        if kind=='F':
            no=[r for r in group if r['old']['solves']+r['old']['hits']==r['new']['solves']+r['new']['hits']]
            if no:summary[key]['unchanged_request_count']=metrics(no)
        print(key,json.dumps(summary[key]['all']),flush=True)
(out/'summary.json').write_text(json.dumps(summary,indent=2))
assert len(rows)==240
print('ALL PAIRED INPUT AND FIXED-RESULT CHECKS PASSED',flush=True)
