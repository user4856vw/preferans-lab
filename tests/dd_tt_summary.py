import csv,json,pathlib,statistics,math,re
root=pathlib.Path('tt-evidence')
fields=('cohort','mode','depth','partial','batch','world')
def read(stem):
    with (root/f'{stem}.csv').open() as f: r=list(csv.DictReader(f))
    d={tuple(int(a[k]) for k in fields):a for a in r}
    assert len(d)==len(r)==21504,(stem,len(d),len(r))
    return d
def equal(a,b):
    assert a.keys()==b.keys()
    assert all(a[k]['values']==b[k]['values'] for k in a),'exact value mismatch'
variants=['old-default','packed-default','packed-misere','hint-misere']
data={(v,i):read(f'{v}-{i}') for v in variants for i in range(4)}
ref=data['old-default',0]
for d in data.values():equal(ref,d)
n0,n1,n2=[read(s) for s in ('count-default','count-misere','count-hint')]
for d in (n0,n1,n2):equal(ref,d)
def log(stem):
    return {k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',(root/f'{stem}.log').read_text())}
counts={s:log(s) for s in ('count-default','count-misere','count-hint')}
assert counts['count-hint']['hash_bytes']==counts['count-misere']['hash_bytes']==33554432
assert counts['count-hint']['hint_matched']>0 and counts['count-hint']['hint_promoted']>0
assert counts['count-hint']['hint_legal']==counts['count-hint']['hint_matched'],'nonlegal exact-key hint'
summary={'exact_values_equal':True,'positions':len(ref),'counts':counts,'groups':{}}
for mode in ('all','trump','nt','misere'):
    for depth in ('all',3,4,5,6,7,8,9,10):
        for cohort in ('all',0,1):
            keys=[k for k in ref if (mode=='all' or mode=='trump' and k[1]<4 or mode=='nt' and k[1]==4 or mode=='misere' and k[1]==5) and (depth=='all' or k[2]==depth) and (cohort=='all' or k[0]==cohort)]
            if not keys:continue
            visits=[sum(int(d[k]['visits']) for k in keys) for d in (n0,n1,n2)]
            row={'positions':len(keys),'visits':visits,'hint_visit_reduction_pct':100*(1-visits[2]/visits[1]) if visits[1] else None}
            for v,base in [('packed-misere','packed-default'),('hint-misere','packed-misere'),('hint-misere','old-default'),('packed-misere','old-default')]:
                ratios=[];cpu=[];tails=[];down=[];worst=[]
                for i in range(4):
                    a,b=data[base,i],data[v,i]
                    av=[int(a[k]['wall_ns']) for k in keys];bv=[int(b[k]['wall_ns']) for k in keys]
                    ratios.append(sum(bv)/sum(av))
                    ac=sum(int(a[k]['cpu_ns']) for k in keys);bc=sum(int(b[k]['cpu_ns']) for k in keys)
                    cpu.append(bc/ac if ac else None)
                    ix=math.ceil(.95*len(keys))-1
                    tails.append(sorted(bv)[ix]/sorted(av)[ix])
                    down.append(sum(y>x for x,y in zip(av,bv))/len(keys))
                    ix=max(range(len(keys)),key=lambda j:bv[j]-av[j])
                    worst.append({'key':keys[ix],'delta_ns':bv[ix]-av[ix],'base_ns':av[ix],'candidate_ns':bv[ix]})
                row[v+'_vs_'+base]={'reduction_pct':100*(1-statistics.median(ratios)),'ratios':ratios,'cpu_ratios':cpu,'p95_ratios':tails,'slower_fraction':down,'worst_absolute':worst}
            g=f'{mode}/{depth}/{cohort}'
            summary['groups'][g]=row
            if g in ('all/all/all','trump/all/all','nt/all/all','misere/all/all','all/10/all','all/all/1'):
                print(g,json.dumps(row),flush=True)
summary['rss_kib']={f'{v}-{i}':int(re.search(r'Maximum resident set size \(kbytes\):\s*(\d+)',(root/f'{v}-{i}-rss.txt').read_text()).group(1)) for v in variants for i in range(4)}
print('counted',json.dumps(counts));print('rss_kib',json.dumps(summary['rss_kib']))
(root/'summary.json').write_text(json.dumps(summary,indent=2))
print('exact_values_equal=true')
