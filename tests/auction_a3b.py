import sys,statistics as s,math,json
from pathlib import Path
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines()]
def rows(tag):return [{k:float(v) if k in ('proxy_ms','verify_ms','proxy','screened','verified','opportunity','base','predicted') else int(v) for k,v in (t.split('=',1) for t in l.split()[1:])} for l in lines if l.startswith(tag+' ')]
H,C,T=map(rows,('A3B_HAND','A3B_CASE','A3B_HOLD'))
assert len(H)==len(T)==24 and len({r['own'] for r in H})==24 and len(C)==24*3*8
assert len({(r['id'],r['co'],r['w']) for r in C})==len(C)
assert all(r['swaps']==1 for r in H)
def emit(tag,d):print(tag,json.dumps(d,sort_keys=True),flush=True)
def stats(a):
 m=s.mean(a);e=2.200985*s.stdev(a)/math.sqrt(len(a))
 return dict(n=len(a),mean=m,ci95=[m-e,m+e],up=sum(x>1e-8 for x in a),down=sum(x< -1e-8 for x in a),worst=min(a),best=max(a))
for cohort in (0,1):
 h=[r for r in H if r['cohort']==cohort];assert len(h)==12
 for co in range(3):
  gains={k:[] for k in ('proxy','screened','verified')};changed={k:0 for k in gains};oracle=[];missed=[];screen_loss=[];verify_delta=[];prediction_error=[];worst={k:0 for k in gains}
  for r in h:
   q=[x for x in C if x['id']==r['id'] and x['co']==co];assert len(q)==8
   for k,a in zip(gains,('pa','sa','va')):
    assert len({x[a] for x in q})==1 and q[0][a] in (-1,q[0]['baseline'],q[0]['cont'])
    changed[k]+=q[0][a]!=q[0]['baseline']
    gains[k].append(s.mean(x[k] for x in q));worst[k]=min(worst[k],*(x[k] for x in q))
   assert r['screen'] or all(x['sa']==x['va']==x['baseline'] for x in q)
   assert q[0]['va'] in (q[0]['sa'],q[0]['baseline'])
   best=max(0,s.mean(x['opportunity'] for x in q),s.mean(x['base'] for x in q))-s.mean(x['base'] for x in q)
   oracle.append(best);missed.append(best if not r['screen'] else 0)
   screen_loss.append(gains['proxy'][-1]-gains['screened'][-1]);verify_delta.append(gains['verified'][-1]-gains['screened'][-1])
   prediction_error.append(q[0]['predicted']-gains['proxy'][-1])
  emit('A3B_SUMMARY',dict(cohort=cohort,co=co,policies={k:dict(**stats(v),changed=changed[k],worst_world=worst[k]) for k,v in gains.items()},screen_loss=stats(screen_loss),verification_delta=stats(verify_delta),proxy_prediction_bias=s.mean(prediction_error),oracle_gap=s.mean(oracle),screen_missed_oracle=s.mean(missed),screen_missed_count=sum(x>1e-8 for x in missed)))
 emit('A3B_COST',dict(cohort=cohort,screened=sum(r['screen'] for r in h),escalated=sum(r['escalate'] for r in h),dd=sum(r['dd'] for r in h),proxy_median_ms=s.median(r['proxy_ms'] for r in h),proxy_max_ms=max(r['proxy_ms'] for r in h),screened_proxy_total_ms=sum(r['proxy_ms'] for r in h if r['screen']),verified_total_ms=sum(r['proxy_ms'] for r in h if r['screen'])+sum(r['verify_ms'] for r in h),verify_max_ms=max(r['verify_ms'] for r in h),views=sum(r['views'] for r in h),substitutions=sum(r['swaps'] for r in h)))
print('A3B_AGGREGATE_PASS')
