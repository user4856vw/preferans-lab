import sys,statistics as s,math,json
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
floats={'gap','risk','estimate','gain','deficit','future','worst','ms','ref_ms','rank_ms'}
def rows(tag):return [{k:float(v) if k in floats else int(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,C,T,R=map(rows,('C0_HAND','C0_CASE','D0_STAGE','D0_HOLD'))
assert len(H)==len(R)==24 and len({r['own'] for r in H})==len({r['twelve'] for r in H})==24
assert len(C)==24*3*6 and len(T)==24*6 and all(r['cancel']==1 for r in H)
assert len({(r['id'],r['co'],r['stage']) for r in C})==len(C)
assert len({(r['id'],r['stage']) for r in T})==len(T)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=s.mean(a);e=2.200985*s.stdev(a)/math.sqrt(len(a))
 return dict(n=len(a),mean=m,ci95=[m-e,m+e],up=sum(x>1e-8 for x in a),down=sum(x< -1e-8 for x in a),worst=min(a),best=max(a))
def ranks(a):
 out=[0.]*len(a);ids=sorted(range(len(a)),key=a.__getitem__);i=0
 while i<len(ids):
  j=i+1
  while j<len(ids) and a[ids[i]]==a[ids[j]]:j+=1
  for k in ids[i:j]:out[k]=(i+j-1)/2
  i=j
 return out
def rho(a,b):
 x,y=ranks(a),ranks(b)
 return s.correlation(x,y) if s.pstdev(x) and s.pstdev(y) else None
for cohort in (0,1):
 h=[r for r in H if r['cohort']==cohort];ids={r['id'] for r in h};assert len(ids)==12
 for stage in range(6):
  t=[r for r in T if r['id'] in ids and r['stage']==stage]
  emit('D0_COST',dict(cohort=cohort,stage=stage,dd=sum(r['dd'] for r in t),median_ms=s.median(r['ms'] for r in t),max_ms=max(r['ms'] for r in t)))
  for co in range(3):
   q=[r for r in C if r['id'] in ids and r['stage']==stage and r['co']==co]
   emit('D0_QUALITY',dict(cohort=cohort,stage=stage,co=co,gain=stats([r['gain'] for r in q]),deficit=stats([r['deficit'] for r in q]),future=stats([r['future'] for r in q]),changed=sum(r['changed'] for r in q),worst_world=min(r['worst'] for r in q),world_down=sum(r['down'] for r in q)))
 for co in range(3):
  q={r['id']:r for r in C if r['id'] in ids and r['stage']==0 and r['co']==co}
  for name in ('keys','margin','longest','voids','cash','first','floor','gap','risk'):
   x=[r[name] if name in r else q[r['id']][name] for r in h]
   emit('C0_FEATURE',dict(cohort=cohort,co=co,feature=name,rho_deficit=rho(x,[q[r['id']]['deficit'] for r in h]),rho_future=rho(x,[q[r['id']]['future'] for r in h]),rho_ref_dd=rho(x,[r['ref_dd'] for r in h])))
 emit('C0_REFERENCE',dict(cohort=cohort,dd=sum(r['ref_dd'] for r in h),median_ms=s.median(r['ref_ms'] for r in h)))
emit('D0_AUDIT',dict(holdings=len(H),cancel_resume=sum(r['cancel'] for r in H),fixed_checkpoint_comparisons=len(H)*6,holdout_dd=sum(r['dd'] for r in R)))
print('D0_AGGREGATE_PASS')
