import csv, json, pathlib, random, statistics, re
root=pathlib.Path('nested-evidence')
files=list(root.rglob('paired.csv'))
assert len(files)==6,files
rows=[]
for f in files:
    with f.open() as s:
        rows.extend({k:int(v) for k,v in x.items()} for x in csv.DictReader(s))
assert len(rows)==180*12,len(rows)
keys=set()
for r in rows:
    key=tuple(r[k] for k in ('convention','shard','deal','seat','cohort','cap'))
    assert key not in keys;keys.add(key)
    assert sum(r[f'base{i}'] for i in range(3))==sum(r[f'new{i}'] for i in range(3))==10
    r['delta']=r[f"new{r['seat']}"]-r[f"base{r['seat']}"]
    assert r['requests']==r['forced']+r['cache_hits']+r['exact_calls']+r['fallback_calls']
    assert r['cap'] in (8,32)
for cv in range(3):
    for shard in range(2):
        for deal in range(30):
            for seat in range(3):
                for cohort in range(2):
                    for cap in (8,32):
                        assert (cv,shard,deal,seat,cohort,cap) in keys
rng=random.Random(2601203)
result=[]
for cv in range(3):
    for cohort in range(2):
        for cap in (8,32):
            a=[r for r in rows if (r['convention'],r['cohort'],r['cap'])==(cv,cohort,cap)]
            assert len(a)==180
            clusters={}
            for r in a:clusters.setdefault((r['shard'],r['deal']),[]).append(r['delta'])
            assert len(clusters)==60 and all(len(x)==3 for x in clusters.values())
            vals=[statistics.mean(x) for x in clusters.values()]
            boots=sorted(statistics.mean(rng.choices(vals,k=len(vals))) for _ in range(10000))
            counts=[sum(r['delta']<0 for r in a),sum(r['delta']==0 for r in a),sum(r['delta']>0 for r in a)]
            baseline=sum(r['base_own_ns'] for r in a);candidate=sum(r['new_own_ns'] for r in a)
            record={'convention':cv,'cohort':cohort,'cap':cap,'paired_seat_cases':len(a),'independent_deals':len(vals),
                    'own_trick_delta':statistics.mean(vals),'cluster_bootstrap_95':[boots[250],boots[9749]],
                    'fewer_equal_more':counts,'worst':max(a,key=lambda r:r['delta']),
                    'controlled_policy_time_ratio':candidate/baseline,
                    'total_suffix_time_ratio':sum(r['new_total_ns'] for r in a)/sum(r['base_total_ns'] for r in a),
                    'counts':{k:sum(r[k] for r in a) for k in ('root_worlds','root_candidates','requests','forced','cache_hits','exact_calls','fallback_calls','inner_worlds')},
                    'max_cache_entries':max(r['peak_cache'] for r in a)}
            result.append(record);print(json.dumps(record),flush=True)
rss={}
for f in root.rglob('resources.txt'):
    m=re.search(r'Maximum resident set size \(kbytes\):\s*(\d+)',f.read_text())
    if m:rss[str(f.parent)]=int(m.group(1))
assert len(rss)==6,rss
(root/'summary.json').write_text(json.dumps({'groups':result,'peak_rss_kib_by_shard':rss,'interpretation':'exploratory cluster bootstrap, unadjusted multiplicity; fixed all-pass suffix corpus, not auction-selected'},indent=2))
print('complete=true, distinct_deals=180, paired_cases=2160, actual_suffix_games=3240')
