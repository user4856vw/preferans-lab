import csv, json, statistics, pathlib, sys
from collections import defaultdict
root=pathlib.Path('evidence')
variants=['base','arith','packed','combined']
data={}
for v in variants:
    for rep in range(3):
        with (root/f'{v}-{rep}.csv').open() as f:
            rows=list(csv.DictReader(f))
        d={(r['path'],r['mode'],r['depth'],r['partial'],r['trial']):r for r in rows}
        assert len(rows)==len(d)==3*6*5*12,(v,rep,len(rows))
        data[v,rep]=d
ref=data['base',0]
for k,d in data.items():
    assert d.keys()==ref.keys(),k
    assert all(r['values']==ref[key]['values'] for key,r in d.items()),k
summary={'positions':len(ref)//3,'value_vectors_per_variant_per_rep':len(ref),'exact_values_equal':True,'variants':{}}
for v in variants[1:]:
    result={}
    for path in ('0','1','2'):
        for depth in ('all','3','5','7','9','10'):
            for mode in ('all','trump','nt','misere'):
                keys=[k for k in ref if k[0]==path and (depth=='all' or k[2]==depth) and (mode=='all' or (mode=='trump' and int(k[1])<4) or (mode=='nt' and k[1]=='4') or (mode=='misere' and k[1]=='5'))]
                ratios=[];cpu_ratios=[]
                for rep in range(3):
                    a,b=data['base',rep],data[v,rep]
                    ratios.append(sum(int(b[k]['wall_ns']) for k in keys)/sum(int(a[k]['wall_ns']) for k in keys))
                    den=sum(int(a[k]['cpu_ns']) for k in keys)
                    if den:cpu_ratios.append(sum(int(b[k]['cpu_ns']) for k in keys)/den)
                result[f'{path}/{depth}/{mode}']={'wall_ratio_reps':ratios,'median_wall_reduction_pct':100*(1-statistics.median(ratios)),'cpu_ratio_reps':cpu_ratios}
    summary['variants'][v]=result
(root/'summary.json').write_text(json.dumps(summary,indent=2))
for v,r in summary['variants'].items():
    for path in ('0','1','2'):
        print(v,path,'all',r[f'{path}/all/all'])
print('exact_values_equal=true')
