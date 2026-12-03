import json, random, statistics, subprocess, sys
from pathlib import Path
bins=sys.argv[1:3];out=Path(sys.argv[3]);out.mkdir(exist_ok=True,parents=True)
lines=[]
for label,exe in zip(('baseline','equivalence'),bins):
    records=[json.loads(l) for l in subprocess.check_output([exe,'line'],text=True).splitlines()]
    (out/(label+'-line.json')).write_text(json.dumps(records,indent=2))
    lines.append(records)
def semantic(z):
    return [{k:v for k,v in x.items() if k not in ('solves','hits')} for x in z]
assert semantic(lines[0])==semantic(lines[1]),'different optimal play/evaluations'
print('BLIND OPENING',json.dumps(lines[0][0]),flush=True)
for rec in lines[0][1:]:print('BLIND LINE',json.dumps(rec),flush=True)
for label,records in zip(('baseline','equivalence'),lines):
    print('LINE WORK',label,json.dumps(dict(solves=sum(r.get('solves',0) for r in records),hits=sum(r.get('hits',0) for r in records))),flush=True)
p=[subprocess.Popen([x,'bench'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1) for x in bins]
rows=[]
def req(i,k,n):
    p[i].stdin.write(f'{k} {n}\n');p[i].stdin.flush()
    s=p[i].stdout.readline()
    if not s:raise RuntimeError('benchmark driver stopped')
    return json.loads(s)
try:
    for k,n in [('C',100),('W',1000)]:
        for j in range(20):
            results=[None,None]
            for i in ((0,1) if j%2==0 else (1,0)):results[i]=req(i,k,n)
            a,b=results
            assert a['moves']==b['moves']==lines[0][0]['moves']
            row=dict(kind=k,batch=j,order='AB' if j%2==0 else 'BA',old=a,new=b);rows.append(row)
            print('PAIR',json.dumps(row),flush=True)
finally:
    for proc in p:
        proc.stdin.close()
        if proc.wait()!=0:raise RuntimeError('driver failed')
(out/'timings.json').write_text(json.dumps(rows,indent=2))
summary={}
for k in ('C','W'):
    z=[r for r in rows if r['kind']==k]
    def total(rr,side,key):return sum(r[side][key] for r in rr)
    def saving(rr,key):return 100*(1-total(rr,'new',key)/total(rr,'old',key))
    # Batch bootstrap captures timing variation on this one fixture; not a deal population CI.
    rng=random.Random(26202);boots=sorted(saving([rng.choice(z) for _ in z],'wall_ms') for j in range(2000))
    n=sum(r['old']['n'] for r in z)
    a={m:total(z,'old',m) for m in ('cpu_ms','wall_ms','solves','hits')}
    b={m:total(z,'new',m) for m in a}
    summary[k]=dict(pairs=len(z),evaluations_per_revision=n,old=a,new=b,
        wall_us_per_eval_old=1000*a['wall_ms']/n,wall_us_per_eval_new=1000*b['wall_ms']/n,
        wall_saving_pct=saving(z,'wall_ms'),cpu_saving_pct=saving(z,'cpu_ms'),
        wall_batch_ci95=[boots[50],boots[1950]],requests_saved_pct=100*(1-(b['solves']+b['hits'])/(a['solves']+a['hits'])),
        slower_batches=sum(r['new']['wall_ms']>r['old']['wall_ms'] for r in z))
    print('BENCHMARK SUMMARY',k,json.dumps(summary[k]),flush=True)
(out/'summary.json').write_text(json.dumps(summary,indent=2))
print('BLIND VERIFICATION AND ALL PAIRED CHECKS PASSED',flush=True)
