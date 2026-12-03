import json,sys
from pathlib import Path
p=Path(sys.argv[1]);data={}
for line in (p/'search.log').read_text().splitlines():
    key,sep,body=line.partition(' ')
    if key in ('SEARCH','MISERE','WITNESS','SCORE'):
        data.setdefault(key,[]).append(json.loads(body))
assert len(data.get('SEARCH',[]))==5 and len(data.get('MISERE',[]))==1 and len(data.get('SCORE',[]))==228
(p/'results.json').write_text(json.dumps(data,indent=2))
for conv in range(3):
    for mask in (2,4,6):
        rows=[x for x in data['SCORE'] if x['convention']==conv and x['whist_mask'] in (mask,0)]
        low=[x for x in rows if x['lower_thirds'] is not None]
        upper=max(x['upper_thirds'] for x in rows)
        lower=max(x['lower_thirds'] for x in low) if low else None
        print('FINANCIAL BOUNDS',json.dumps(dict(convention=conv,whist_mask=mask,lower_thirds=lower,upper_thirds=upper,
             matching=lower==upper,lower_witnesses=[x for x in low if x['lower_thirds']==lower],
             upper_candidates=[{k:x[k] for k in ('mode','level','whist_mask','upper_thirds')} for x in rows if x['upper_thirds']==upper])),flush=True)
