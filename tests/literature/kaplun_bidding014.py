import json,sys,collections,statistics as st,math
from pathlib import Path
lines=(Path(sys.argv[1])/'search.log').read_text().splitlines();assert lines[-1]=='AK-B-014 VERIFIED'
d=collections.defaultdict(list)
for l in lines[:-1]:
 k,_,v=l.partition(' ');d[k].append(json.loads(v))
assert len(d['HIST'])==10 and len(d['COMPAT'])==d['COMPATIBILITY'][0][1]
assert len(d['LEAD'])==10*len(d['COMPAT'])
assert len(d['DRAW'])==384 and len(d['PLAN'])==3 and len(d['AUCTION'])==128
for k in ('HIST','COMPATIBILITY','FINANCE','PLAN'):print(k,json.dumps(d[k]),flush=True)
fin={(co,t,a):[w,m0,m1,s0,s1] for co,t,a,w,m0,m1,s0,s1 in d['FINANCE']}
assert fin[2,8,2][0]-fin[2,8,1][0]==8
for co in range(3):
 print('REDISTRIBUTION',json.dumps(dict(convention=co,direct=fin[co,8,2][0]-fin[co,8,1][0],score_delta=(fin[co,8,2][3]-fin[co,8,1][3])/3)))
cards=d['CARDS'][0];sk=cards.index(1)
for x in cards:
 rows=[r for r in d['LEAD'] if r['card']==x]
 print('LEAD_SUMMARY',json.dumps(dict(card=x,n=len(rows),dd_hist=collections.Counter(r['dd'] for r in rows),split_low=collections.Counter(str(r['lo']) for r in rows),split_high=collections.Counter(str(r['hi']) for r in rows),tie_split_changes=sum(r['lo']!=r['hi'] for r in rows))))
def stats(v):
 n=len(v);mu=st.mean(v);h=1.96*st.stdev(v)/math.sqrt(n)
 return dict(n=n,delta=mu,approx95=[mu-h,mu+h],better=sum(x>0 for x in v),worse=sum(x<0 for x in v),worst=min(v),best=max(v))
for p in d['PLAN']:
 m=p['model'];rows=[r for r in d['DRAW'] if r['model']==m];assert len(rows)==128
 for label,j in [('source_SK',sk),('trained_best',p['best'])]:
  delta=[(r['score3'][j]-r['score3'][sk])/3 for r in rows]
  print('HOLDOUT',json.dumps(dict(model=m,lead=cards[j],policy=label,mean_score=st.mean(r['score3'][j]/3 for r in rows),mean_direct=st.mean(r['whists'][j] for r in rows),sets=sum(r['tricks'][j]<7 for r in rows),same_dd=sum(r['tricks'][j]==r['tricks'][sk] for r in rows),same_dd_different_score=sum(r['tricks'][j]==r['tricks'][sk] and r['score3'][j]!=r['score3'][sk] for r in rows),**stats(delta))))
r=d['AUCTION'];assert [x['i'] for x in r]==list(range(128))
print('AUCTION_SUMMARY',json.dumps(dict(pass_mean=st.mean(x['pass']/3 for x in r),continue_mean=st.mean(x['continue']/3 for x in r),pass_decl_hist=collections.Counter(x['pass_tricks'][2] for x in r),continue_decl_hist=collections.Counter(x['continue_tricks'][1] for x in r),**stats([(x['continue']-x['pass'])/3 for x in r]))))
print('AK-B-014 SUMMARY VERIFIED')
