import json,sys,statistics as s,math,collections
from pathlib import Path
p=Path(sys.argv[1]);d=collections.defaultdict(list)
for l in (p/'search.log').read_text().splitlines():
 if l=='AK-B-006 PASS':continue
 k,_,v=l.partition(' ');d[k].append(json.loads(v))
assert len(d['LEAD'])==10 and len(d['WITNESS'])==7 and d['RECORD']==[[2,5]]
assert len(d['DRAW'])==256 and [r[0] for r in d['DRAW']]==list(range(256))
assert len(d['SCORE'])==24
for k in ('LEAD','RECORD','WITNESS','SCORE'):
 print(k,json.dumps(d[k]),flush=True)
rows=d['DRAW'];n=len(rows);hist=collections.Counter(r[2] for r in rows)
def wilson(k):
 z=1.95996398454;p=k/n;den=1+z*z/n;c=(p+z*z/(2*n))/den;h=z*math.sqrt(p*(1-p)/n+z*z/(4*n*n))/den
 return [max(0,c-h),min(1,c+h)]
print('CONDITIONAL',json.dumps(dict(n=n,hist=hist,mean=s.mean(r[2] for r in rows),success={t:dict(count=sum(r[2]>=t for r in rows),wilson95=wilson(sum(r[2]>=t for r in rows))) for t in (6,7)})),flush=True)
for co in range(3):
 x=[r[3+co]/3 for r in rows];mu=s.mean(x);h=1.9693*s.stdev(x)/math.sqrt(n)
 print('ONE_WHISTER_DELTA',json.dumps(dict(convention=co,mean=mu,ci95=[mu-h,mu+h],negative=sum(v<0 for v in x),positive=sum(v>0 for v in x),worst=min(x))),flush=True)
score={(co,l,t,a):v/3 for co,l,t,a,v in d['SCORE']}
for co in range(3):
 for a in (1,2):
  six=5*score[co,6,7,2]+score[co,6,6,a];seven=5*score[co,7,7,2]+score[co,7,6,a]
  print('SIX_GAME_COMPARISON',json.dumps(dict(convention=co,failed_defender_split=[a,4-a],six=six,seven=seven,delta=seven-six)),flush=True)
print('AK-B-006 VERIFIED')
