import json,sys,collections,statistics as st,math
from pathlib import Path
lines=(Path(sys.argv[1])/'search.log').read_text().splitlines();assert lines[-1]=='AK-B-010 VERIFIED'
d=collections.defaultdict(list)
for line in lines[:-1]:
 k,_,v=line.partition(' ');d[k].append(json.loads(v))
assert d['RESULT']==[[1,8,1]] and d['PREFIX']==[[0,4,1]]
assert len(d['LEAD'])==10 and d['FINANCE'][2]==[2,-120,210,330]
cards=d['CARDS'][0];sk=cards.index(1)
for k in ('LEAD','PREFIX','RESULT','FINANCE','CARDS','PLAN'):print(k,json.dumps(d[k]))
# sole third-hand whister; hero passer, successful game: -40; failure
# gives doubled mountain penalty and half combined defensive whists.
# Reconstruct score exactly from the implemented settlement:
def score(t):
 short=max(0,8-t);pool=6 if not short else 0
 stake=12;mount=stake*short
 # for one whister, no liability unless no defensive tricks; hero
 # receives half of combined consolation and whists on undertrick.
 wh=(stake*(10-t)+2*stake*short)//2 if short else 0
 liability=stake//2*max(0,1-(10-t))
 return (10*(-2*pool+mount+liability)+3*wh)/3
assert score(8)==-40 and score(7)==70
for plan in d['PLAN']:
 m=plan['model'];rows=[r for r in d['DRAW'] if r['model']==m];assert len(rows)==128
 for label,j in [('spade',sk),('trained_club',plan['club']),('trained_best',plan['best'])]:
  vals=[r['tricks'][j] for r in rows];delta=[score(r['tricks'][j])-score(r['tricks'][sk]) for r in rows];mu=st.mean(delta);h=1.96*st.stdev(delta)/math.sqrt(len(delta))
  print('HOLDOUT',json.dumps(dict(model=m,lead=cards[j],policy=label,n=len(rows),set_count=sum(t<8 for t in vals),mean_tricks=st.mean(vals),mean_score=st.mean(score(t) for t in vals),delta=mu,approx95=[mu-h,mu+h],better=sum(v>0 for v in delta),worse=sum(v<0 for v in delta),worst=min(delta))))
print('AK-B-010 SUMMARY VERIFIED')
