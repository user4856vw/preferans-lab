import json,subprocess,sys
from pathlib import Path
bins=sys.argv[1:3];ref=sys.argv[3];out=Path(sys.argv[4]);out.mkdir(exist_ok=True,parents=True)
def run(exe,*args):
    return [json.loads(l) for l in subprocess.check_output([exe,*args],text=True).splitlines()]
for mode in ('line','audit','branches'):
    records=[]
    for label,exe in zip(('baseline','equivalence'),bins):
        rows=run(exe,mode)
        (out/f'{label}-{mode}.json').write_text(json.dumps(rows,indent=2))
        records.append(rows)
    def semantic(rows):return [{k:v for k,v in x.items() if k not in ('solves','hits')} for x in rows]
    assert semantic(records[0])==semantic(records[1]),f'{mode} differential mismatch'
    for row in records[0]:print('VERIFIED '+mode.upper(),json.dumps(row),flush=True)
    if mode=='line':
        principal=records[0]
        for label,rows in zip(('baseline','equivalence'),records):
            print('LINE WORK',label,json.dumps(dict(solves=sum(r.get('solves',0) for r in rows),hits=sum(r.get('hits',0) for r in rows))),flush=True)
    elif mode=='audit':
        print('PRIOR LINE DEVIATIONS',json.dumps([r for r in records[0] if 'illegal_prior_move' in r or ('value' in r and r['value']!=r['best'])]),flush=True)
    else:
        independent_branches=run(ref,'branches')
        (out/'standalone-branches.json').write_text(json.dumps(independent_branches,indent=2))
        assert records[0]==independent_branches,'independent opening branch mismatch'
        print('OPENING BRANCH COVERAGE',json.dumps(dict(positions=len(independent_branches),moves=sum(len(r['moves']) for r in independent_branches))),flush=True)
standalone=run(ref)
(out/'standalone.json').write_text(json.dumps(standalone,indent=2))
a=[{k:r[k] for k in ('ply','moves','choice')} for r in principal if 'ply' in r]
b=[r for r in standalone if 'ply' in r]
assert a==b,'independent rule/minimax mismatch'
assert principal[-1]['result']==standalone[-1]['result']==standalone[-1]['taken']
print('STANDALONE RESULT',json.dumps(standalone[-1]),flush=True)
print('PRELIMINARY SEVEN-TRICK PREDICTION', 'CONFIRMED' if standalone[-1]['result']==7 else 'CONTRADICTED',flush=True)
print('AK-P-007 THREE-WAY VERIFICATION PASSED',flush=True)
