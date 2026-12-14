#!/usr/bin/env python3
"""Find nonzero raw outcome fixtures using a prebounded grid, then check role and arm semantics."""
import argparse
import json
from pathlib import Path
import sys
import subprocess

parser=argparse.ArgumentParser()
parser.add_argument('source_checkout',type=Path)
parser.add_argument('probe',type=Path)
parser.add_argument('output',type=Path)
parser.add_argument('sign_probe',type=Path)
args=parser.parse_args()
sys.dont_write_bytecode=True
sys.path.insert(0,str(args.source_checkout/'tests'))
from stage_three_oracle import Checker, encode
from stage_three_records import check_record

probe=Checker(args.probe)
vote, mean='voting@1','expected-tricks@1'
report=[]
signs=subprocess.run([args.sign_probe.resolve()],capture_output=True,check=True,text=True)
sign_rows=[list(map(int,l.split())) for l in signs.stdout.splitlines()]
assert len(sign_rows)==6*3*3*11*11 and len({tuple(row[:5]) for row in sign_rows})==len(sign_rows)
for mode,declarer,seat,a,b,result in sign_rows:
    utility=(a-b if mode==5 else b-a) if seat==declarer else (b-a if mode==5 else a-b)
    assert utility==result,(mode,declarer,seat,a,b,result,utility)
print(f'Actual native utility matches the role/contract sign table for {len(sign_rows)} inputs.',flush=True)
for trump,misere in ((0,0),(4,0),(4,1)):
    for legacy in (0,1):
        examples={}
        count=0
        cfg=dict(trump=trump,misere=bool(misere),budget=7,cards=4,
                 sampling='legacy-replacement@1' if legacy else 'uniform-distinct@1',
                 a=vote,b=mean,opponents=mean)
        for seed in range(1,65):
            case=(seed,4,7,trump,misere,legacy,0)
            rows,err=probe.call([encode('deal',(*case,deal,vote,mean,mean)) for deal in range(9)])
            assert len(rows)==9,err
            for deal,row in enumerate(rows):
                count+=1
                result=row['result']
                outcomes=check_record(result,cfg)
                for seat,(value,first) in enumerate(outcomes):
                    role='declarer' if seat==result['declarer'] else 'defender'
                    if not value or role in examples:
                        continue
                    a,b=probe.call([encode('deal',(*case,deal,mean,vote,mean)),
                                    encode('deal',(*case,deal,mean,mean,mean))])[0]
                    swapped=check_record(a['result'],dict(cfg,a=mean,b=vote))
                    control=check_record(b['result'],dict(cfg,a=mean,b=mean))
                    assert result['hands']==a['result']['hands']==b['result']['hands']
                    assert [d for d,_ in outcomes]==[-d for d,_ in swapped]
                    assert control==[(0,-1)]*3
                    for left,right in zip(result['seats'],a['result']['seats'],strict=True):
                        assert left['a']==right['b'] and left['b']==right['a']
                    examples[role]=dict(seed=seed,deal=deal,seat=seat,delta=value,first=first,
                                        original=result,swapped=a['result'],control=b['result'])
            if len(examples)==2:
                break
        report.append(dict(config=cfg,search_grid='seeds 1..64, each of 9 rotations',inspected=count,examples=examples))
        print(json.dumps({'contract':[trump,misere],'with_replacement':bool(legacy),'inspected':count,
            'examples':{role:{k:v for k,v in detail.items() if k not in ('original','swapped','control')}
                        for role,detail in examples.items()}}),flush=True)
assert any(row['examples'] for row in report), 'bounded raw replay control did not contain a nonzero outcome'
args.output.write_text(json.dumps({'native_utility_signs':sign_rows,'raw_search':report},separators=(',',':'))+'\n')
