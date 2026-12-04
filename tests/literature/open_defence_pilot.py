import json,sys,statistics,math
from pathlib import Path
p=Path(sys.argv[1]);d={}
for line in (p/'search.log').read_text().splitlines():
 k,_,v=line.partition(' ');d.setdefault(k,[]).append(json.loads(v))
assert len(d['CASE'])==324 and len(d['ROOT'])==10
assert all(sum(r['histogram'])==66 for r in d['ROOT'])
assert sum(d['ROOT_ORACLE'][0])==66
def avg(v):return statistics.mean(v)
def stats(v,ci):
 m=avg(v);h=1.96*statistics.stdev(v)/math.sqrt(len(v))
 return dict(mean=m,approx_normal95=[m-h,m+h] if ci else None,negative=avg([int(x<0) for x in v]),tie=avg([int(x==0) for x in v]),worst=min(v),best=max(v))
root=[dict(card=r['card'],mean= sum(i*n for i,n in enumerate(r['histogram']))/66,set_count=sum(r['histogram'][:7]),histogram=r['histogram']) for r in d['ROOT']]
print('ROOT_SUMMARY',json.dumps(dict(moves=root,oracle=d['ROOT_ORACLE'][0],choices=d['EXACT_CHOICES'][0])),flush=True)
out=[]
for co in range(4):
 z=[r for r in d['CASE'] if r['cohort']==co]
 assert len(z)==(66 if co<2 else 96)
 assert len({r['id'] for r in z})==len(z)
 for k in range(len(z[0]['variants'])):
  a=[r['variants'][k] for r in z];b=[r['variants'][0] for r in z];ci=co>=2
  aa=[int(x['tricks'][2]<7) for x in a];bb=[int(x['tricks'][2]<7) for x in b]
  row=dict(cohort=co,n=len(z),policy=a[0]['policy'],set_rate=avg(aa),paired_set_delta=stats([x-y for x,y in zip(aa,bb)],ci),new_sets=sum(x>y for x,y in zip(aa,bb)),lost_sets=sum(x<y for x,y in zip(aa,bb)),trick_delta=stats([x['tricks'][2]-y['tricks'][2] for x,y in zip(a,b)],ci),low_spade_rate=avg([int(x['lead'] in (5,7)) for x in a]),lead_changed=avg([int(x['lead']!=y['lead']) for x,y in zip(a,b)]),worlds=sum(x['worlds'] for x in a),decisions=sum(x['decisions'] for x in a),exact=sum(x['exact'] for x in a),cpu_seconds=sum(x['us'] for x in a)/1e6,scores=[])
  for c in range(4):
   row['scores'].append({name:stats([sum(x['scores'][c][j]-y['scores'][c][j] for j in ids)/12 for x,y in zip(a,b)],ci) for name,ids in [('first',[0]),('second',[1]),('defenders',[0,1])]})
  print('SUMMARY',json.dumps(row),flush=True);out.append(row)
(p/'summary.json').write_text(json.dumps(dict(root=root,oracle=d['ROOT_ORACLE'],choices=d['EXACT_CHOICES'],summary=out),indent=2))
print('OPEN DEFENCE EXACT OBJECTIVES PILOT COMPLETED',flush=True)
