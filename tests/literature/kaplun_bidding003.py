import json,sys,statistics,math,collections
from pathlib import Path
p=Path(sys.argv[1]);d={}
for line in (p/'search.log').read_text().splitlines():
 k,_,v=line.partition(' ');d.setdefault(k,[]).append(json.loads(v))
plans={r['talon']:r for r in d['PLAN']};rows=d['TEST'];assert len(plans)==231 and len(rows)==924
groups=collections.defaultdict(list)
for r in rows:groups[r['talon']].append(r)
assert all(len(rs)==4 and len(set([r['first'] for r in rs]+plans[t]['training']))==8 for t,rs in groups.items())
assert len(d['FIXTURE'])==5 and len(d['ROOT'])==10
def stats(v,ci=None):
 m=statistics.mean(v)
 return dict(mean=m,approx_normal95=ci,negative=statistics.mean(x<0 for x in v),tie=statistics.mean(x==0 for x in v),worst=min(v),best=max(v))
def strat(fn):
 vals=[[fn(r) for r in rs] for rs in groups.values()]
 m=statistics.mean(map(statistics.mean,vals));h=1.96*math.sqrt(sum(statistics.variance(v)/len(v) for v in vals))/len(vals)
 return stats([x for v in vals for x in v],[m-h,m+h])
print('FIXTURES',json.dumps({k:d[k] for k in ('ROOT','REPLAY','FIXTURE','WITNESS','FINANCE')}),flush=True)
for co in range(3):
 for lead in range(3):
  for pol in range(3):
   v=[r for r in d['HIST_R'] if r['conv']==co and r['leader']==lead and r['policy']==pol]
   print('HIST_R_SUMMARY',json.dumps(dict(conv=co,leader=lead,policy=pol,n=len(v),hist=dict(collections.Counter(r['tricks'][2] for r in v)),score=statistics.mean(r['score']/3 for r in v))),flush=True)
out=[]
for co in range(3):
 def data(r):return r['conventions'][co]
 for pol in range(3):
  seat=[strat(lambda r: data(r)['raspas'][pol][i][0]) for i in range(3)]
  advantage=strat(lambda r:(data(r)['raspas'][pol][0][1]-data(r)['raspas'][pol][2][1])/3)
  print('SEATING',json.dumps(dict(conv=co,policy=pol,leader_tricks=seat,third_vs_first_whists=advantage)),flush=True)
  for b in range(2):
   for kind in (0,2):
    def delta(r):return (data(r)['bid'][b][kind+1]-data(r)['raspas'][pol][0][1])/3
    proxy=[r for r in rows if r['both_pass_proxy']]
    row=dict(conv=co,raspas_policy=pol,bid_policy=b,cardplay='dd' if kind==0 else 'open',success=strat(lambda r:int(data(r)['bid'][b][kind]>=6)),delta=strat(delta),pass_score=strat(lambda r:data(r)['raspas'][pol][0][1]/3),bid_score=strat(lambda r:data(r)['bid'][b][kind+1]/3),proxy_n=len(proxy),proxy_delta=stats([delta(r) for r in proxy]) if proxy else None)
    print('PAIRED',json.dumps(row),flush=True);out.append(row)
(p/'summary.json').write_text(json.dumps(dict(fixtures={k:d[k] for k in ('ROOT','REPLAY','FIXTURE','WITNESS','FINANCE')},results=out),indent=2))
print('AK-B-003 BID VS RASPAS PILOT COMPLETED',flush=True)
