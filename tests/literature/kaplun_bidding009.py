import json,sys,collections,statistics as st,math
from pathlib import Path
p=Path(sys.argv[1]);lines=(p/'search.log').read_text().splitlines();assert lines[-1]=='AK-B-009 VERIFIED'
data=collections.defaultdict(list)
for l in lines[:-1]:
 k,_,v=l.partition(' ');data[k].append(json.loads(v))
assert data['RECORD']==[[3,2,5]] and len(data['HIST'])==5
assert data['PRICE']==[[2,88,80,140],[4,88,160,280],[6,88,240,420]]
r=data['DRAW'];assert len(r)==128 and [x['i'] for x in r]==list(range(128))
for k in ('RECORD','PRICE','HIST','SEARCH','ONE_TRICK'):print(k,json.dumps(data[k]))
for label,q in [('forced',r),('auction_proxy',[x for x in r if x['proxy']])]:
 if not q:continue
 print('BID',json.dumps(dict(cohort=label,n=len(q),hist=collections.Counter(x['dd'] for x in q),mean=st.mean(x['bid']/3 for x in q))))
 for pol in range(2):
  for z in range(2):
   for j in range(3):
    key=f'p{pol}z{z}';v=[(x[key][j]-x['bid'])/3 for x in q];n=len(v);m=st.mean(v);h=1.96*st.stdev(v)/math.sqrt(n) if n>1 else None
    print('PAIRED',json.dumps(dict(cohort=label,n=n,policy=pol,zero_mountain_sufficient=bool(z),price=2*(j+1),pass_mean=st.mean(x[key][j]/3 for x in q),pass_minus_bid=m,approx95=[m-h,m+h] if h is not None else None,pass_better=sum(x>0 for x in v),bid_better=sum(x<0 for x in v),worst_pass_delta=min(v),best_pass_delta=max(v),tricks=collections.Counter(x[f'tr{pol}'][1] for x in q))))
print('AK-B-009 SUMMARY VERIFIED')
