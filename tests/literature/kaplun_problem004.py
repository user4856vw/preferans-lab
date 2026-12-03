import json,subprocess,sys
from pathlib import Path
bins=sys.argv[1:3];out=Path(sys.argv[3]);out.mkdir(exist_ok=True,parents=True)
for mode in ('line','critical'):
    records=[]
    for label,exe in zip(('baseline','equivalence'),bins):
        rows=[json.loads(l) for l in subprocess.check_output([exe,mode],text=True).splitlines()]
        (out/f'{label}-{mode}.json').write_text(json.dumps(rows,indent=2))
        records.append(rows)
    def semantic(rows):return [{k:v for k,v in x.items() if k not in ('solves','hits')} for x in rows]
    assert semantic(records[0])==semantic(records[1]),f'{mode} differential mismatch'
    for row in records[0]:print('VERIFIED '+mode.upper(),json.dumps(row),flush=True)
    if mode=='line':
        for label,rows in zip(('baseline','equivalence'),records):
            print('LINE WORK',label,json.dumps(dict(solves=sum(r.get('solves',0) for r in rows),hits=sum(r.get('hits',0) for r in rows))),flush=True)
    else:
        deviations=[r for r in records[0] if r.get('stage')==3 and r['value']!=r['best']]
        print('PRIOR LINE NONOPTIMAL MOVES',json.dumps(deviations),flush=True)
print('AK-P-004 DIFFERENTIAL VERIFICATION PASSED',flush=True)
