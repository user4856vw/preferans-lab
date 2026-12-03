import json,sys,math,statistics
from pathlib import Path
p=Path(sys.argv[1])
data={}
for line in (p/'search.log').read_text().splitlines():
    key,_,body=line.partition(' ')
    if key in ('META','WORLDS','CLASS','SCORE'):
        data.setdefault(key,[]).append(json.loads(body))
meta=data['META'][0];rows=data['CLASS'];a=meta['pilot'];b=meta['holdout'];n=a+b
assert len(rows)==162 and len(data['WORLDS'][0])==n and len(set(data['WORLDS'][0]))==n
assert all(len(r['samples'])==n for r in rows)
assert len(data['SCORE'])==198
score={(r['convention'],r['level'],r['tricks']):r for r in data['SCORE']}
(p/'raw-results.json').write_text(json.dumps(data,indent=2))
def compact(r):return {k:r[k] for k in ('id','mode','discard','members','hostile_tricks','hostile_west_cards','hostile_east_cards','refutes_higher_guarantee','extra')}
print('GUARANTEE UPPER',json.dumps(dict(all_ordinary_refuted=all(r['refutes_higher_guarantee'] for r in rows if r['mode']!='M'),all_misere_refuted=all(r['refutes_higher_guarantee'] for r in rows if r['mode']=='M'),unresolved=[compact(r) for r in rows if not r['refutes_higher_guarantee']],ordinary_classes=sum(r['mode']!='M' for r in rows),misere_classes=sum(r['mode']=='M' for r in rows),sample_solves=len(rows)*n,extra_solves=sum(r['extra'] for r in rows))),flush=True)
def hist(v):return [v.count(i) for i in range(11)]
for mode in ('S','H','D','C','NT','M'):
    z=[r for r in rows if r['mode']==mode]
    z.sort(key=lambda r:(statistics.mean(r['samples'][a:])*(1 if mode!='M' else -1),-r['id']),reverse=True)
    print('DENOMINATION',json.dumps(dict(mode=mode,classes=len(z),best_mean=compact(z[0]),validation_histogram=hist(z[0]['samples'][a:]),validation_mean=statistics.mean(z[0]['samples'][a:]))),flush=True)
base=next(r for r in rows if r['mode']=='NT' and set(r['discard'])=={'C7','D7'})
base_s=next(r for r in rows if r['mode']=='S' and set(r['discard'])=={'C7','D7'})
def values(r,level,conv,field='single_thirds'):
    return [score[conv,level,t][field]/3 for t in r['samples']]
def wilson(k,n):
    z=1.959963984540054;q=k/n;d=1+z*z/n
    c=(q+z*z/(2*n))/d;h=z*math.sqrt(q*(1-q)/n+z*z/(4*n*n))/d
    return [max(0,c-h),min(1,c+h)]
def summarize(r,level,conv):
    v=values(r,level,conv);tricks=r['samples'][a:];fail=sum(t>0 if level==0 else t<level for t in tricks)
    delta=[x-y for x,y in zip(v[a:],values(base,7,conv)[a:])]
    md=statistics.mean(delta);half=1.96*statistics.stdev(delta)/math.sqrt(b)
    return dict(**compact(r),level=level,pilot_mean=statistics.mean(v[:a]),validation_mean=statistics.mean(v[a:]),failure_count=fail,failure_rate=fail/b,failure_wilson95=wilson(fail,b),mean_shortfall=statistics.mean(t if level==0 else max(0,level-t) for t in tricks),mean_shortfall_given_failure=(sum(t if level==0 else max(0,level-t) for t in tricks)/fail if fail else None),worst_sample_score=min(v[a:]),validation_histogram=hist(tricks),paired_delta_vs_7NT=md,paired_normal95=[md-half,md+half],both_whisters_score_bounds=[statistics.mean(values(r,level,conv,'both_low_thirds')[a:]),statistics.mean(values(r,level,conv,'both_high_thirds')[a:])])
all_results=[]
for conv in range(3):
    choices=[summarize(r,l,conv) for r in rows for l in ([0] if r['mode']=='M' else range(6,11))]
    choices.sort(key=lambda x:(-x['pilot_mean'],x['id'],x['level']))
    # Report pilot-selected candidates on untouched holdout, plus exploratory
    # holdout leader explicitly distinguished from preregistered pilot ranking.
    top=choices[:5]
    exploratory=max(choices,key=lambda x:x['validation_mean'])
    print('FINANCIAL',json.dumps(dict(convention=conv,pilot_top5=top,holdout_exploratory_best=exploratory,benchmark_7NT=summarize(base,7,conv),benchmark_7S=summarize(base_s,7,conv))),flush=True)
    all_results.append(dict(convention=conv,choices=choices))
(p/'financial.json').write_text(json.dumps(all_results,indent=2))
print('AK-P-008 BOUNDED BLIND SEARCH PASSED',flush=True)
