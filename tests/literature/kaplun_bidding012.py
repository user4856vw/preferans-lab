import json,sys,collections,statistics as st,math
from pathlib import Path
lines=(Path(sys.argv[1])/'search.log').read_text().splitlines();assert lines[-1]=='AK-B-012 VERIFIED'
d=collections.defaultdict(list)
for line in lines[:-1]:
 k,_,v=line.partition(' ');d[k].append(json.loads(v))
assert d['RESULT']==[[0,2,8]] and d['PREFIX']==[[0,0,3]]
assert len(d['LEAD'])==10 and len(d['FIRST'])==4
assert len(d['RETURN'])==12
for k in ('LEAD','PREFIX','RESULT','WITNESS','FIRST','RETURN','FINANCE','CARDS','PLAN'):print(k,json.dumps(d[k]))
cards=d['CARDS'][0];sp=cards.index(7);club=cards.index(29)
scoremap={t:s/3 for co,t,s in d['FINANCE'] if co==2}
# Passing first hand; sole second-hand whister. Mirror current Leningrad
# settlement, including undertrick consolation, gentleman split and
# whister mountain liability if no defensive tricks.
def score(t):
 short=max(0,7-t);pool=4 if not short else 0;stake=8
 mount=stake*short
 wh=(stake*(10-t)+2*stake*short)//2 if short else 0
 liability=stake//2*max(0,2-(10-t))
 return (10*(-2*pool+mount+liability)+3*wh)/3
assert all(score(t)==v for t,v in scoremap.items())
for plan in d['PLAN']:
 m=plan['model'];rows=[r for r in d['DRAW'] if r['model']==m];assert len(rows)==128
 assert plan['club']==club
 for label,j in [('spade',sp),('club',club),('trained_best',plan['best'])]:
  vals=[r['tricks'][j] for r in rows];delta=[score(r['tricks'][j])-score(r['tricks'][sp]) for r in rows];mu=st.mean(delta);h=1.96*st.stdev(delta)/math.sqrt(len(delta))
  print('HOLDOUT',json.dumps(dict(model=m,lead=cards[j],policy=label,n=len(rows),set_count=sum(t<7 for t in vals),mean_tricks=st.mean(vals),mean_score=st.mean(score(t) for t in vals),delta=mu,approx95=[mu-h,mu+h],better=sum(v>0 for v in delta),worse=sum(v<0 for v in delta),worst=min(delta))))
# B010 existing heldout club vs SK, same 32/128 design, but different
# holding, contract, hypothesis definitions. Descriptive only.
ref=[2.71875,.453125,4.984375]
for m in range(3):
 rows=[r for r in d['DRAW'] if r['model']==m]
 print('CROSS_EXAMPLE',json.dumps(dict(model=m,b010_club_minus_spade=ref[m],b012_club_minus_spade=st.mean(score(r['tricks'][club])-score(r['tricks'][sp]) for r in rows))))
print('AK-B-012 SUMMARY VERIFIED')
