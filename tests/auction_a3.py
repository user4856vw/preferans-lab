import sys,statistics as s,math,json
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
def rows(tag):return [{k:float(v) if k in ('gain','delta','base','ms') else int(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,C,T=map(rows,('A3_HAND','A3_CASE','A3_HOLD'))
assert len(H)==len(T)==24 and len({r['own'] for r in H})==24 and len(C)==24*3*8
assert len({(r['id'],r['co'],r['w']) for r in C})==len(C)
for cohort in (0,1):
 h=[r for r in H if r['cohort']==cohort];assert len(h)==12
 for co in range(3):
  gains=[];regret=[];changed=0;worst=0
  for r in h:
   q=[x for x in C if x['id']==r['id'] and x['co']==co];assert len(q)==8 and len({x['action'] for x in q})==1
   assert q[0]['action'] in (-1,r['cont'],r['baseline'])
   changed+=q[0]['action']!=r['baseline']
   g=s.mean(x['gain'] for x in q);gains.append(g)
   # Ex-post finite holdout best mean among three arms; upward-biased proxy, not true regret.
   regret.append(max(0,s.mean(x['delta'] for x in q),s.mean(x['base'] for x in q))-s.mean(x['base']+x['gain'] for x in q))
   worst=min(worst,*(x['gain'] for x in q))
  m=s.mean(gains);e=2.200985*s.stdev(gains)/math.sqrt(len(gains))
  print('A3_SUMMARY',json.dumps(dict(cohort=cohort,co=co,n=len(h),mean=m,ci95=[m-e,m+e],changed=changed,up=sum(x>1e-9 for x in gains),down=sum(x< -1e-9 for x in gains),worst=min(gains),worst_world=worst,holdout_oracle_gap=s.mean(regret))))
 print('A3_COST',json.dumps(dict(cohort=cohort,dd=sum(r['dd'] for r in h),orders=sum(r['orders'] for r in h),escalated=sum(r['escalated'] for r in h),median_ms=s.median(r['ms'] for r in h),max_ms=max(r['ms'] for r in h),early=sum(r['n']==4 for r in h),views=sum(r['views'] for r in h),swaps=sum(r['swaps'] for r in h))))
print('A3_AGGREGATE_PASS')
