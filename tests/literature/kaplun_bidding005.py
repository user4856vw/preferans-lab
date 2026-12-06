import json,sys,collections,statistics as st,math
from pathlib import Path
lines=(Path(sys.argv[1])/'search.log').read_text().splitlines();assert lines[-1]=='AK-B-005 VERIFIED'
d=collections.defaultdict(list)
for l in lines[:-1]:
 k,_,v=l.partition(' ');d[k].append(json.loads(v))
assert d['PROTOCOL']==[[6,7]] and len(d['LEAD'])==10 and len(d['WITNESS'][0])==27
assert len(d['ACTUAL'])==33 and len(d['RETURN'])==99 and len(d['DRAW'])==256
for k in ('ROOT','LEAD','PREFIX','WITNESS','HALF','MODEL'):print(k,json.dumps(d[k]),flush=True)
for t in (6,5,4):
 print('SOURCE_ACTUAL',json.dumps([r for r in d['ACTUAL'] if r[:2]==[2,t]]))
 print('SOURCE_RETURN',json.dumps([r for r in d['RETURN'] if r[:2]==[2,t]]))
def stats(v):
 n=len(v);m=st.mean(v);h=1.96*st.stdev(v)/math.sqrt(n)
 return dict(n=n,delta=m,approx95=[m-h,m+h],better=sum(x>0 for x in v),worse=sum(x<0 for x in v),worst=min(v),best=max(v))
for model in range(2):
 q=[x for x in d['DRAW'] if x['model']==model];assert [x['i'] for x in q]==list(range(128))
 print('DD',json.dumps(dict(model=model,hist=collections.Counter(x['dd'] for x in q))))
 for other in ('half','return','ordinary_return','keep_consolation'):
  for seat in (1,2):
   print('PAIRED',json.dumps(dict(model=model,seat=seat+1,alternative=other,full_whist_mean=st.mean(x['actual'][seat]/3 for x in q),alternative_mean=st.mean(x[other][seat]/3 for x in q),**stats([(x['actual'][seat]-x[other][seat])/3 for x in q]))))
print('AK-B-005 SUMMARY VERIFIED')
