import json,sys,collections,statistics as st,math
from pathlib import Path
lines=(Path(sys.argv[1])/'search.log').read_text().splitlines();assert lines[-1]=='AK-B-013 VERIFIED'
d=collections.defaultdict(list)
for l in lines[:-1]:
 k,_,v=l.partition(' ');d[k].append(json.loads(v))
assert len(d['HIST'])==10 and d['COMPATIBILITY'][0][1]>0
assert d['PRICE']==[[2,64,280,240],[4,64,560,480],[6,64,840,720]]
assert len(d['SEARCH'])==2 and len(d['HIST_RASPAS'])==4 and len(d['DEFENCE'])==5
for k in ('HIST','DEFENCE','COMPATIBILITY','CONCESSION','SEARCH','HIST_RASPAS','PRICE'):
 print(k,json.dumps(d[k]),flush=True)
rows=d['DRAW'];assert len(rows)==128 and [r['i'] for r in rows]==list(range(128))
def compare(v):
 n=len(v);m=st.mean(v);h=1.96*st.stdev(v)/math.sqrt(n) if n>1 else None
 return dict(n=n,delta=m,approx95=[m-h,m+h] if h is not None else None,better=sum(x>0 for x in v),worse=sum(x<0 for x in v),worst=min(v),best=max(v))
for label,q in [('forced',rows),('allpass_proxy',[x for x in rows if x['proxy']])]:
 if not q:continue
 print('BID',json.dumps(dict(cohort=label,n=len(q),hist=collections.Counter(x['dd'] for x in q),mean=st.mean(x['bid']/3 for x in q))))
 for pol in range(2):
  for z in range(2):
   for j in range(3):
    key=f'p{pol}z{z}'
    v=[(x[key][j]-x['bid'])/3 for x in q]
    print('PAIRED',json.dumps(dict(cohort=label,policy=pol,zero_mountain_sufficient=bool(z),price=2*(j+1),pass_mean=st.mean(x[key][j]/3 for x in q),tricks=collections.Counter(x[f'tr{pol}'][0] for x in q),**compare(v))))
for label,q in [('forced_opponent_6S',rows),('opponent_6S_proxy',[x for x in rows if x['opp_proxy']])]:
 if not q:
  print('OPPONENT',json.dumps(dict(cohort=label,n=0)));continue
 print('OPPONENT',json.dumps(dict(cohort=label,hist=collections.Counter(x['opp_dd'] for x in q),defence_mean=st.mean(x['defence']/3 for x in q),**compare([(x['defence']-x['bid'])/3 for x in q]))))
print('AK-B-013 SUMMARY VERIFIED')
