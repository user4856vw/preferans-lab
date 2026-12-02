import csv, io, json, pathlib, subprocess, sys, statistics, math, re
root=pathlib.Path('order-evidence');root.mkdir(exist_ok=True)
default=[2,246,2,6,5,0]
fields=('cohort','mode','depth','partial','batch','world')
def rows(s):
    out=list(csv.DictReader(io.StringIO(s)))
    d={tuple(int(r[f]) for f in fields):r for r in out}
    assert len(d)==len(out)
    return d
def equal(a,b):
    assert a.keys()==b.keys()
    assert all(a[k]['values']==b[k]['values'] for k in a),'exact evaluation mismatch'
def invoke(exe,phase,group,cfg):
    p=subprocess.run([exe,'assets',phase,group,*map(str,cfg)],capture_output=True,text=True,check=True)
    return rows(p.stdout)
def select():
    cfg=default.copy();journal=[]
    exe='build-count/dd-ordering-perf'
    for group,idx in [('trump',0),('nt',2),('misere',4)]:
        ref=invoke(exe,'tune',group,cfg)
        base=sum(int(r['visits']) for r in ref.values())
        assert base>0
        cache={}
        def score(c):
            key=tuple(c)
            if key not in cache:
                d=invoke(exe,'tune',group,c)
                equal(ref,d)
                cache[key]=sum(int(r['visits']) for r in d.values())
                journal.append({'group':group,'config':c.copy(),'visits':cache[key]})
            return cache[key]
        # All existing options on each coordinate; two deterministic passes.
        # Ties retain the incumbent, no holdout observations used.
        coords=[(idx,1,10),(idx+1,1,6)]
        if group=='trump':coords.extend([(idx+1,6,6),(idx+1,36,10)])
        else:coords.append((idx+1,6,10))
        for _ in range(2):
            for i,stride,n in coords:
                old=cfg.copy()
                candidates=[old.copy() for v in range(n)]
                for v,c in enumerate(candidates):
                    c[i]=old[i]-((old[i]//stride)%n)*stride+v*stride
                cfg=min([old,*candidates],key=score).copy()
        print('tuning',group,'baseline_visits',base,'selected_visits',score(cfg),'config',cfg,flush=True)
    (root/'frozen.json').write_text(json.dumps(cfg))
    (root/'tuning.json').write_text(json.dumps(journal,indent=2))
    print('frozen',cfg,flush=True)
def summary():
    cfg=json.loads((root/'frozen.json').read_text())
    variants=['old-default','old-tuned','packed-default','packed-tuned']
    data={}
    for v in variants:
        for i in range(4):
            data[v,i]=rows((root/f'{v}-{i}.csv').read_text())
    reference=data['old-default',0];assert len(reference)==10752
    for d in data.values():equal(reference,d)
    n0=rows((root/'count-default.csv').read_text());n1=rows((root/'count-tuned.csv').read_text())
    equal(reference,n0);equal(reference,n1)
    groups={}
    for group in ('all','trump','nt','misere'):
        for depth in ('all',3,4,5,6,7,8,9,10):
            for cohort in ('all',0,1):
                keys=[k for k in reference if (group=='all' or group=='trump' and k[1]<4 or group=='nt' and k[1]==4 or group=='misere' and k[1]==5) and (depth=='all' or k[2]==depth) and (cohort=='all' or k[0]==cohort)]
                if keys:groups[f'{group}/{depth}/{cohort}']=keys
    results={}
    for g,keys in groups.items():
        va=sum(int(n0[k]['visits']) for k in keys);vb=sum(int(n1[k]['visits']) for k in keys)
        row={'positions':len(keys),'visits_default':va,'visits_tuned':vb,'visit_reduction_pct':100*(1-vb/va) if va else None}
        for v,base in [('old-tuned','old-default'),('packed-tuned','packed-default'),('packed-default','old-default'),('packed-tuned','old-default')]:
            ratios=[];cpu=[];tails=[];down=[]
            for i in range(4):
                a,b=data[base,i],data[v,i]
                av=[int(a[k]['wall_ns']) for k in keys];bv=[int(b[k]['wall_ns']) for k in keys]
                ratios.append(sum(bv)/sum(av))
                ac=sum(int(a[k]['cpu_ns']) for k in keys);bc=sum(int(b[k]['cpu_ns']) for k in keys)
                cpu.append(bc/ac if ac else None)
                ix=math.ceil(.95*len(keys))-1
                tails.append(sorted(bv)[ix]/sorted(av)[ix])
                down.append(sum(y>x for x,y in zip(av,bv))/len(keys))
            row[v+'_vs_'+base]={'reduction_pct':100*(1-statistics.median(ratios)),'ratios':ratios,'cpu_ratios':cpu,'p95_ratios':tails,'slower_fraction':down}
        results[g]=row
        if g in ('all/all/all','trump/all/all','nt/all/all','misere/all/all','all/10/all','all/all/1'):
            print(g,json.dumps(row),flush=True)
    (root/'summary.json').write_text(json.dumps({'frozen':cfg,'exact_values_equal':True,'groups':results},indent=2))
    print('exact_values_equal=true',flush=True)
if sys.argv[1]=='tune':select()
else:summary()
