import json,sys,collections,statistics as st,math
from pathlib import Path
p=Path(sys.argv[1]);d=collections.defaultdict(list)
for l in (p/'search.log').read_text().splitlines():
 if l=='AK-B-007 PASS':continue
 k,_,v=l.partition(' ');d[k].append(json.loads(v))
assert len(d['MAX'])==5 and [r[1] for r in d['MAX']]==[5,4,4,4,4]
assert len(d['COMPATIBLE'])==8 and len({r['dead'] for r in d['COMPATIBLE']})==8
assert d['R4_WITNESS']==[[1,1,7,1]] and len(d['SPADE_BRANCH'])==2
for k in ('MAX','COMPATIBLE','R4_WITNESS','SPADE_BRANCH'):print(k,json.dumps(d[k]),flush=True)
rows=d['PILOT'];assert len(rows)==48 and [r['id'] for r in rows]==list(range(48))
assert all(sum(r[k])==10 and len(r[k])==4 for r in rows for k in ('raspas0','raspas1'))
assert all(r['bid_mountain'][1]==68+4*max(0,6-r['dd']) for r in rows)
def passmount(r,price,policy,dealer,zero_dealer=False):
 t=r['raspas'+str(policy)]
 # Gross scores: common amnesty subtraction cannot affect relative rank.
 # Active zero: choose usual 2*price writeoff; dealer zero choose either
 # pool (no mountain reduction) or illustrative same-size writeoff.
 return [g+price*n-(2*price if not n and (j!=3 or zero_dealer) else 0) for j,(g,n) in enumerate(zip([70,68,70,dealer],t))]
def compare(a):
 n=len(a)
 if not n:return None
 w=sum(a);z=1.95996398454;p=w/n;den=1+z*z/n;c=(p+z*z/(2*n))/den;h=z*math.sqrt(p*(1-p)/n+z*z/(4*n*n))/den
 return dict(n=n,count=w,rate=p,wilson95=[max(0,c-h),min(1,c+h)])
def paired(b,a):
 x=[int(u)-int(v) for u,v in zip(b,a)];n=len(x)
 if not n:return None
 m=st.mean(x);se=st.stdev(x)/math.sqrt(n) if n>1 else None
 return dict(n=n,pass_minus_bid=m,pass_only=sum(v==1 for v in x),bid_only=sum(v==-1 for v in x),ties=sum(v==0 for v in x),approx95=[m-1.96*se,m+1.96*se] if se is not None else None)
def win(m):return m[1]<min(m[0],m[2],*m[3:]) if len(m)==4 else m[1]<min(m[0],m[2])
for label,q in [('forced',rows),('pass_proxy',[r for r in rows if r['first_pass_proxy'] and r['third_pass_proxy'] and r['third_after_bid_proxy']])]:
 print('BID_PILOT',json.dumps(dict(cohort=label,n=len(q),success=compare([r['dd']>=6 for r in q]),hist=dict(collections.Counter(r['dd'] for r in q)),modes=dict(collections.Counter(r['mode'] for r in q)))),flush=True)
 if not q:continue
 for price in (2,4,6):
  for policy in (0,1):
   b=[win(r['bid_mountain']) for r in q];a=[win(passmount(r,price,policy,70)[:3]) for r in q]
   print('ACTIVE_RANK',json.dumps(dict(cohort=label,price=price,policy=policy,bid=compare(b),allpass=compare(a),paired=paired(a,b),pass_hero_hist=dict(collections.Counter(r['raspas'+str(policy)][1] for r in q)))),flush=True)
   if price==2 and label=='forced':
    for g in (66,68,70,72,76):
     for zero in (False,True):
      b=[win(r['bid_mountain']+[g]) for r in q];a=[win(passmount(r,price,policy,g,zero)) for r in q]
      print('FOUR_RANK',json.dumps(dict(dealer=g,zero_writeoff=zero,policy=policy,bid=compare(b),allpass=compare(a),paired=paired(a,b))),flush=True)
print('AK-B-007 VERIFIED')
