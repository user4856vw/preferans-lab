import csv, glob, collections, json, sys
paths=sorted(glob.glob('collected/**/worlds-*.csv',recursive=True))
worlds=collections.defaultdict(dict)
cards={2:"Q spades",10:"Q hearts",11:"J hearts",15:"7 hearts",16:"A diamonds",19:"J diamonds",27:"J clubs",30:"8 clubs"}
for p in paths:
    with open(p) as f:
        for row in csv.DictReader(f):
            r={k:int(v) for k,v in row.items()}
            i,c=r['world'],r['card']
            assert 0<=i<3003 and c in cards and c not in worlds[i],(p,i,c)
            assert all(sum(r[f'{m}{j}'] for j in range(3))==10 for m in ['asc','desc'])
            worlds[i][c]=r
assert all(set(w)==set(cards) for w in worlds.values())
n=len(worlds)
summary={'completed_worlds':n,'required_worlds':3003,'complete':n==3003,'shard_files':len(paths),'models':{},'actual':[]}
for m in ['greedy','asc0','desc0']:
    result={}
    for c,label in cards.items():
        vals=[w[c][m] for w in worlds.values()]
        d=[w[c][m]-w[16][m] for w in worlds.values()]
        result[label]={'sum':sum(vals),'mean':sum(vals)/n if n else None,'paired_vs_ace_diamonds':dict(sorted(collections.Counter(d).items()))}
    summary['models'][m]=result
for w in worlds.values():
    if any(r['actual'] for r in w.values()):
        assert all(r['actual'] for r in w.values())
        summary['actual'].append({cards[c]:r for c,r in w.items()})
if n==3003:
    assert len(summary['actual'])==1
    expected={2:11550,10:18266,11:15719,15:11310,16:10432,19:10524,27:14014,30:10742}
    assert all(summary['models']['greedy'][cards[c]]['sum']==s for c,s in expected.items()),'greedy differential mismatch'
with open('summary.json','w') as f: json.dump(summary,f,indent=2)
print(json.dumps(summary,indent=2))
if not summary['complete']:
    print('::warning::Incomplete coverage: do not interpret partial means as exhaustive results.')
