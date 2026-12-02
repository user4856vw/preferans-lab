import csv,json,statistics,pathlib,re,math
root=pathlib.Path('evidence')
variants=['base','arith','packed','combined']
modes=['off','on']
data={};logs={};rss={}
keyfields=('cohort','mode','depth','partial','batch','world')
for mode in modes:
    for variant in variants:
        for rep in range(4):
            stem=f'{mode}-{variant}-{rep}'
            with (root/f'{stem}.csv').open() as f:
                rows=list(csv.DictReader(f))
            d={tuple(int(r[k]) for k in keyfields):r for r in rows}
            assert len(d)==len(rows)==10752,(stem,len(d),len(rows))
            data[mode,variant,rep]=d
            log=(root/f'{stem}.log').read_text()
            logs[stem]={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',log)}
            assert logs[stem]['positions']==10752,stem
            if mode=='on':
                assert logs[stem]['hits3']>0 and logs[stem]['hits4']>0,stem
                assert logs[stem]['misses3']==logs[stem]['misses4']==0,stem
            rss[stem]=int(re.search(r'Maximum resident set size \(kbytes\):\s*(\d+)',(root/f'{stem}-rss.txt').read_text()).group(1))
ref=data['off','base',0]
for k,d in data.items():
    assert d.keys()==ref.keys(),k
    assert all(r['values']==ref[key]['values'] for key,r in d.items()),k
def pctile(xs,p):
    return sorted(xs)[math.ceil(len(xs)*p)-1]
def compare(mode,variant,refmode,refvariant,keys):
    ratios=[];cpu=[];tails=[];medians=[];base_ms=[];new_ms=[];slower=[]
    for rep in range(4):
        a,b=data[refmode,refvariant,rep],data[mode,variant,rep]
        av=[int(a[k]['wall_ns']) for k in keys];bv=[int(b[k]['wall_ns']) for k in keys]
        ratios.append(sum(bv)/sum(av))
        base_ms.append(sum(av)/1e6);new_ms.append(sum(bv)/1e6)
        ac=sum(int(a[k]['cpu_ns']) for k in keys);bc=sum(int(b[k]['cpu_ns']) for k in keys)
        cpu.append(bc/ac if ac else None)
        tails.append(pctile(bv,.95)/pctile(av,.95))
        medians.append(statistics.median(bv)/statistics.median(av))
        slower.append(sum(y>x for x,y in zip(av,bv))/len(av))
    return {'positions':len(keys),'wall_ratios':ratios,'median_reduction_pct':100*(1-statistics.median(ratios)),
        'cpu_ratios':cpu,'p95_ratios':tails,'median_latency_ratios':medians,'fraction_positions_slower':slower,
        'base_ms':base_ms,'candidate_ms':new_ms}
groups={}
for cohort in ('all',0,1):
    for depth in ('all',3,4,5,6,7,8,9,10):
        for contract in ('all','trump','nt','misere'):
            keys=[k for k in ref if (cohort=='all' or k[0]==cohort) and (depth=='all' or k[2]==depth) and
                (contract=='all' or contract=='trump' and k[1]<4 or contract=='nt' and k[1]==4 or contract=='misere' and k[1]==5)]
            if keys:groups[f'{cohort}/{depth}/{contract}']=keys
summary={'exact_values_equal':True,'positions':len(ref),'runs':len(data),'rss_kib':rss,'counters':logs,'comparisons':{}}
for mode in modes:
    for variant in variants:
        if variant=='base':continue
        name=f'{mode}/{variant}_vs_base'
        summary['comparisons'][name]={g:compare(mode,variant,mode,'base',keys) for g,keys in groups.items()}
for variant in variants:
    summary['comparisons'][f'on_vs_off/{variant}']={g:compare('on',variant,'off',variant,keys) for g,keys in groups.items()}
summary['comparisons']['integrated_combined_vs_original_off']={g:compare('on','combined','off','base',keys) for g,keys in groups.items()}
(root/'integrated-summary.json').write_text(json.dumps(summary,indent=2))
for name,groups in summary['comparisons'].items():
    for g in ('all/all/all','0/all/all','1/all/all','all/all/trump','all/all/nt','all/all/misere','all/10/all'):
        a=groups[g]
        print(name,g,'reduction_pct',round(a['median_reduction_pct'],3),'ratios',a['wall_ratios'],
              'p95_ratios',a['p95_ratios'],'base_ms',a['base_ms'],'candidate_ms',a['candidate_ms'])
print('rss_kib',json.dumps(rss))
print('first_run_counters',json.dumps({k:v for k,v in logs.items() if k.endswith('-0')}))
print('exact_values_equal=true')
