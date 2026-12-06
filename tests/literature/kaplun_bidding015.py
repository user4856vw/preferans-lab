import json,sys,collections,statistics as st,math
from pathlib import Path
lines=(Path(sys.argv[1])/'search.log').read_text().splitlines();assert lines[-1]=='AK-B-015 VERIFIED'
d=collections.defaultdict(list)
for l in lines[:-1]:
 k,_,v=l.partition(' ');d[k].append(json.loads(v))
assert d['CATEGORIES']==[[171,57,3]] and len(d['HIST'])==5
assert d['SURRENDER'][0][0]==-480 and d['SURRENDER'][0][1]!=-480
assert len(d['SEARCH3'])==4 and len(d['SEARCH4'])==4 and len(d['HIST_RASPAS'])==4
assert len(d['PRICE'])==9 and [r for r in d['PRICE'] if r[:2]==[6,6]][0][2]==-480
for k in ('HIST','SURRENDER','SEARCH3','SEARCH4','HIST_RASPAS','PRICE','CATEGORIES'):print(k,json.dumps(d[k]),flush=True)
rows=d['TALON'];assert len(rows)==1848 and len(d['TALON_SUM'])==231
assert len({r['talon'] for r in rows})==231
for i in range(231):
 q=[r for r in rows if r['id']==i]
 assert [r['draw'] for r in q]==list(range(8))
 assert len({(r['talon'],r['mode'],r['dead'],r['surrender']) for r in q})==1
def stats(v):
 n=len(v);mu=st.mean(v);h=1.96*st.stdev(v)/math.sqrt(n) if n>1 else None
 return dict(n=n,delta=mu,approx95=[mu-h,mu+h] if h is not None else None,better=sum(x>0 for x in v),worse=sum(x<0 for x in v),worst=min(v),best=max(v))
for cat in [-1,0,1,2]:
 q=[r for r in rows if cat<0 or r['category']==cat]
 groups=collections.defaultdict(list)
 for r in q:groups[r['id']].append(r)
 # The same frozen plan is used for eight worlds; cluster summaries by
 # talon. Across talons, counts are exact, tactical values estimates.
 print('TALON_STATS',json.dumps(dict(category=cat,n=len(q),talons=len(groups),success=sum(r['dd']>=7 for r in q),played_mean=st.mean(r['played']/3 for r in q),chosen_mean=st.mean(r['chosen']/3 for r in q),surrender_talons=sum(v[0]['surrender'] for v in groups.values()),talons_with_success=sum(any(r['dd']>=7 for r in v) for v in groups.values()),talons_all_success=sum(all(r['dd']>=7 for r in v) for v in groups.values()),hist=collections.Counter(r['dd'] for r in q))))
r=d['DRAW'];assert [x['i'] for x in r]==list(range(128))
assert all(sum(x[k])==10 for x in r for k in ('tr0','tr1','four0','four1'))
for label,q in [('forced',r),('auction_proxy',[x for x in r if x['proxy']])]:
 if not q:continue
 print('BID',json.dumps(dict(cohort=label,n=len(q),hist=collections.Counter(x['dd'] for x in q),surrenders=sum(x['surrender'] for x in q),played_mean=st.mean(x['played']/3 for x in q),chosen_mean=st.mean(x['bid']/3 for x in q),surrender_effect=stats([(x['bid']-x['played'])/3 for x in q]))))
 for pol in range(2):
  print('RASPAS_VARIANT',json.dumps(dict(cohort=label,policy=pol,n=len(q),three=collections.Counter(x[f'tr{pol}'][1] for x in q),four=collections.Counter(x[f'four{pol}'][1] for x in q),dealer=collections.Counter(x[f'four{pol}'][3] for x in q))))
  for z in range(2):
   for j in range(3):
    key=f'p{pol}z{z}'
    for bid in ('played','bid'):
     print('PAIRED',json.dumps(dict(cohort=label,policy=pol,zero_mountain_sufficient=bool(z),price=2*(j+1),bid_policy=bid,pass_mean=st.mean(x[key][j]/3 for x in q),**stats([(x[key][j]-x[bid])/3 for x in q]))))
print('AK-B-015 SUMMARY VERIFIED')
