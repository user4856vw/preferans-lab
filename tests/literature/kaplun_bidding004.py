import json,sys,statistics,math,collections
from pathlib import Path
p=Path(sys.argv[1]);d={}
for line in (p/'search.log').read_text().splitlines():
 k,_,v=line.partition(' ');d.setdefault(k,[]).append(json.loads(v))
groups={(r['s'],r['c']):r for r in d['STRATUM']}
cases=collections.defaultdict(list)
for r in d['CASE']:cases[r['s'],r['c']].append(r)
assert len(groups)==20 and set(groups)==set(cases)
assert sum(g['population'] for g in groups.values())==184756
assert sum(len(cases[k]) for k in ((0,0),(3,4)))==572
assert all(len(cases[k])==g['n'] and len({r['west'] for r in cases[k]})==g['n'] for k,g in groups.items())
assert len(d['WITNESS'])==6
N=184756;ex={(0,0),(3,4)}
score={(co,t):v/3 for co,t,v in d['SCORE_TABLE'][0]}
def estimate(keys,fn):
 total=sum(groups[k]['population'] for k in keys);m=0;var=0
 for k in keys:
  n=groups[k]['n'];pop=groups[k]['population'];w=pop/total
  v=[fn(r) for r in cases[k]];m+=w*statistics.mean(v)
  if n<pop:var+=w*w*(1-n/pop)*statistics.variance(v)/n
 h=1.96*math.sqrt(var)
 return dict(mean=m,approx_normal95=[m-h,m+h],se=math.sqrt(var))
out=[]
for k,g in sorted(groups.items()):
 print('STRATUM_RESULT',json.dumps(dict(**g,histograms=[dict(collections.Counter(r['dd'][i] for r in cases[k])) for i in range(6)])),flush=True)
for label,keys in [('all',list(groups)),('extreme',list(ex)),('ordinary',[k for k in groups if k not in ex])]:
 for i in range(6):
  row=dict(cohort=label,mode=0 if i<3 else 3,leader=i%3,n=sum(len(cases[k]) for k in keys),population=sum(groups[k]['population'] for k in keys),success=estimate(keys,lambda r:int(r['dd'][i]>=8)),mean_tricks=estimate(keys,lambda r:r['dd'][i]),histogram={t:estimate(keys,lambda r:int(r['dd'][i]==t))['mean'] for t in range(11)},observed_min=min(r['dd'][i] for k in keys for r in cases[k]))
  row['score']=[estimate(keys,lambda r:score[co,r['dd'][i]]) for co in range(3)]
  print('DD_SUMMARY',json.dumps(row),flush=True);out.append(row)
 for l in range(3):
  row=dict(cohort=label,leader=l,club_minus_spade_success=estimate(keys,lambda r:int(r['dd'][l+3]>=8)-int(r['dd'][l]>=8)),club_minus_spade_score=[estimate(keys,lambda r:score[co,r['dd'][l+3]]-score[co,r['dd'][l]]) for co in range(3)])
  print('PAIRED',json.dumps(row),flush=True)
prefix=[r for r in d['CASE'] if 'prefix' in r];assert len(prefix)==40
for label,rows in [('all',prefix),('ordinary',[r for r in prefix if (r['s'],r['c']) not in ex]),('extreme',[r for r in prefix if (r['s'],r['c']) in ex])]:
 for j in range(4):
  v=[r['prefix'][j] for r in rows if r['prefix'][j][0]>=0]
  print('PREFIX',json.dumps(dict(cohort=label,scenario=j,n=len(v),dd_made=sum(x[0]>=8 for x in v),safe_made=sum(x[1]>=8 for x in v),high_made=sum(x[2]>=8 for x in v),safe_lost=sum(x[0]>=8>x[1] for x in v),high_lost=sum(x[0]>=8>x[2] for x in v),safe_better=sum(x[1]>x[2] for x in v),high_better=sum(x[2]>x[1] for x in v),nodes=sum(x[3] for x in v))),flush=True)
 for m in (0,3):
  for pol in range(3):
   v=[next(x['tricks'] for x in r['games'] if x['mode']==m and x['policy']==pol) for r in rows]
   print('CLOSED',json.dumps(dict(cohort=label,mode=m,policy=pol,n=len(v),made=sum(t>=8 for t in v),mean=statistics.mean(v),minimum=min(v))),flush=True)
(p/'summary.json').write_text(json.dumps(dict(dd=out,witness=d['WITNESS'],strata=d['STRATUM'],prefix_raw=prefix),indent=2))
print('AK-B-004 SAFETY PLAY PILOT COMPLETED',flush=True)
