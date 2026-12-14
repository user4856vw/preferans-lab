#!/usr/bin/env python3
"""Independent raw-record aggregation, protocol checks and extended historical parity."""
import argparse
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import statistics
import subprocess

from paired_oracle import legal, play
from paired_legacy_parity import CASES, run
from stage_three_oracle import Checker, encode


def arm_tricks(raw, arm, tested, field, config):
    deck=[frozenset(c for c in range(32) if word & (1<<c)) for word in raw['hands']]
    assert all(len(h)==config['cards'] for h in deck)
    assert len(set.union(set(),*deck))==3*config['cards']
    hands, table, leader=tuple(deck), (), raw['leader']
    taken=0
    assert len(arm['path'])==len(arm['decisions'])==3*config['cards']
    for card, step in zip(arm['path'],arm['decisions'],strict=True):
        actor=(leader+len(table))%3
        assert step['actor']==actor and step['policy']==(config[field] if actor==tested else config['opponents'])
        active=legal(hands[actor],table,config['trump'])
        assert card in active
        assert 1<=step['support']<=42_678_636
        n=step['denominator']
        assert step['duplicates']==n-step['unique']
        if len(active)==1:
            assert step['method']=='forced' and n==0 and not step['moves']
        else:
            assert n==(config['budget'] if config['sampling']=='legacy-replacement@1'
                        else min(config['budget'],step['support']))
            rows=step['moves']
            assert {r[0] for r in rows}==active and len(rows)==len(active)
            assert all(0<=r[1]<=config['cards']*n and 0<=r[2]<=n and 0<=r[3]<=n for r in rows)
            assert sum(r[2] for r in rows)>=n
            maximizes=(actor==raw['declarer'])!=config['misere']
            merit=lambda r: r[2] if step['policy']=='voting@1' else r[1] if maximizes else -r[1]
            assert max(rows,key=lambda r:(merit(r),-r[0]))[0]==card
        hands,table,leader,gain=play(hands,table,leader,card,config['trump'],raw['declarer'])
        taken+=gain
    assert not any(hands) and not table and taken==arm['tricks']
    return taken


def check_record(raw,config):
    assert raw['leader']==raw['index']%3 and raw['declarer']==raw['index']//3%3
    assert len(raw['seats'])==3
    out=[]
    for seat,pair in enumerate(raw['seats']):
        assert pair['tested']==seat
        a,b=pair['a'],pair['b']
        ta=arm_tricks(raw,a,seat,'a',config)
        tb=arm_tricks(raw,b,seat,'b',config)
        assert [d['analysisSeed'] for d in a['decisions']]==[d['analysisSeed'] for d in b['decisions']]
        first=next((i for i,(l,r) in enumerate(zip(a['path'],b['path'],strict=True)) if l!=r),-1)
        signed=(tb-ta)*(1 if (seat==raw['declarer'])!=config['misere'] else -1)
        assert pair['delta']==signed, f'reversed B-A on deal {raw["index"]}, seat {seat}'
        assert pair['firstDivergence']==first
        out.append((signed,first))
    return out


def reconstruct(rows):
    means=[statistics.mean(d for d,_ in row) for row in rows]
    values=[v for row in rows for v,_ in row]
    return {
        'wins':sum(v>0 for v in values),'ties':sum(v==0 for v in values),'losses':sum(v<0 for v in values),
        'differentLines':sum(i>=0 for row in rows for _,i in row),
        'meanSignedDelta':statistics.mean(means) if means else None,
        'clusterSE':statistics.stdev(means)/math.sqrt(len(means)) if len(means)>1 else None,
        'completed':len(rows),'comparisons':len(values),
        'sumSeatDeltas':sum(values),'sumSquaredDealTotals':sum(sum(v for v,_ in row)**2 for row in rows),
    }


def t975(df):
    # Independent Simpson quadrature and bisection. No production table or expansion.
    a=math.exp(math.lgamma((df+1)/2)-math.lgamma(df/2))/math.sqrt(df*math.pi)
    def mass(x):
        n=8192
        step=x/n
        def density(i):
            return a*math.exp(-((df+1)/2)*math.log1p((i*step)**2/df))
        return step/3*(density(0)+density(n)+sum((4 if i%2 else 2)*density(i) for i in range(1,n)))
    low,high=0,15
    for _ in range(40):
        mid=(low+high)/2
        if mass(mid)<.475:
            low=mid
        else:
            high=mid
    return (low+high)/2


def check_summary(summary, rows):
    independent=reconstruct(rows)
    for k,v in independent.items():
        actual=summary[k]
        assert actual==v or (isinstance(v,float) and math.isclose(actual,v,rel_tol=0,abs_tol=1e-12)), (k,actual,v)
    se=independent['clusterSE']
    if se is None:
        assert summary['interval95Low'] is None and summary['interval95High'] is None
    else:
        mean=independent['meanSignedDelta']
        q=t975(len(rows)-1)
        assert math.isclose(summary['interval95Low'],mean-q*se,rel_tol=0,abs_tol=1e-7)
        assert math.isclose(summary['interval95High'],mean+q*se,rel_tol=0,abs_tol=1e-7)
    return independent


def aggregation(host_dir, probe):
    host=json.loads((host_dir/'qualification-aggregation.json').read_text())
    manifest, raw=host['manifest'],host['raw']
    assert [r['index'] for r in raw]==list(range(len(raw)))
    sums=check_summary(manifest['summary'],[check_record(r,manifest['config']) for r in raw])
    assert manifest['started']==len(raw)+manifest['failed']+manifest['censored']
    assert manifest['requested']==manifest['started']+manifest['notStarted']
    fixture_file=host_dir/'qualification-statistics-fixtures.json'
    fixtures=json.loads(fixture_file.read_text())
    for fixture in fixtures:
        rows=[[(v,-1) for v in row] for row in fixture['rawSeatDeltas']]
        check_summary(fixture['summary'],rows)
    csv_fields=list(csv.DictReader(io.StringIO((host_dir/'qualification-summary.csv').read_text())))
    assert len(csv_fields)==1
    csv_row=csv_fields[0]
    assert [int(csv_row[k]) for k in ('requested','started','completed','failed','censored','not_started')]==[
        manifest['requested'],manifest['started'],len(raw),manifest['failed'],manifest['censored'],manifest['notStarted']]
    assert math.isclose(float(csv_row['mean_signed_delta']),sums['meanSignedDelta'],abs_tol=1e-12)
    fields=('a','b','opponents')
    for k in ('clusterSE','interval95Low','interval95High'):
        column={'clusterSE':'cluster_se','interval95Low':'interval_95_low','interval95High':'interval_95_high'}[k]
        assert math.isclose(float(csv_row[column]),manifest['summary'][k],abs_tol=1e-12)
    print(json.dumps({'experiment':'recovered-host-records','replays':6*len(raw),'fixtures':len(fixtures),'summary':sums,
                      'state':{k:manifest[k] for k in ('requested','started','failed','censored','notStarted')}}))
    check=Checker(probe)
    for trump,misere in ((0,0),(4,0),(4,1)):
        settings=[('voting@1','expected-tricks@1','voting@1'),('expected-tricks@1','voting@1','voting@1'),
                  ('expected-tricks@1','expected-tricks@1','voting@1')]
        for legacy in (0,1):
            commands=[encode('deal',(6,4,7,trump,misere,legacy,0,deal,*pair))
                      for deal in (0,2,5,8) for pair in settings]
            result,_=check.call(commands)
            assert len(result)==len(commands)
            outcomes=[]
            for idx,response in enumerate(result):
                pq=settings[idx%3]
                cfg=dict(zip(fields,pq,strict=True),trump=trump,misere=bool(misere),budget=7,cards=4,
                         sampling='legacy-replacement@1' if legacy else 'uniform-distinct@1')
                detail=response['result']
                outcomes.append([d for d,_ in check_record(detail,cfg)])
                if idx%3==2:
                    assert outcomes[-3]==[-d for d in outcomes[-2]] and outcomes[-1]==[0,0,0]
            print(json.dumps({'trump':trump,'misere':misere,'replacement':legacy,'paired_records':len(commands),
                              'outcomes':outcomes}))


def history(baseline, candidate, probe, out):
    flag_cases=[
        ('--deals',3,'--samples',1,'--cards',1,'--seed',1,'--trump','spades','--workers',1),
        ('--deals',4,'--samples',64,'--cards',2,'--seed',994,'--misere','--workers',2),
        ('--deals',9,'--samples',16,'--cards',3,'--seed',60924,'--trump','hearts','--workers',3),
        ('--deals',10,'--samples',64,'--cards',3,'--seed',7259,'--trump','clubs','--workers','auto'),
        ('--deals',1,'--samples',2,'--cards',10,'--seed',4,'--misere','--workers',1),
        ('--deals',3,'--samples',16,'--cards',10,'--seed',34982,'--trump','diamonds','--workers',2),
        ('--deals',2,'--samples',7,'--cards',6,'--seed',240957,'--misere','--workers',2),
        ('--deals',5,'--samples',64,'--cards',4,'--seed',1239,'--trump','nt','--workers',1),
    ]
    for spec in (*CASES,*flag_cases):
        old, revised=run(baseline,spec), run(candidate,spec)
        assert old['stdout']==revised['stdout'],spec
        print(json.dumps({'baseline':old,'candidate':revised,'sha256':hashlib.sha256(old['stdout'].encode()).hexdigest()}))
    check=Checker(probe)
    fixtures=[(6730303,31),(6,7)]
    for seed,budget in fixtures:
        policies=('voting@1','expected-tricks@1')
        results,stderr=check.call([encode('deal',(seed,4,budget,4,1,0,0,i,*policies,opponents))
                                   for i in range(9) for opponents in policies])
        comparisons=[[[p['delta'],p['firstDivergence']] for p in r['result']['seats']] for r in results]
        change=[i for i in range(9) if [v[0] for v in comparisons[2*i]]!=[v[0] for v in comparisons[2*i+1]]]
        if seed==6:
            assert 5 in change and comparisons[11][1][0]==-3
        out.joinpath(f'opponent-{seed}-{budget}.json').write_text(json.dumps(
            {'seed':seed,'budget':budget,'changed_outcomes':change,'comparisons':comparisons},indent=2)+'\n')
        print(json.dumps({'fixture':[seed,budget],'changed_outcomes':change}))


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    commands=parser.add_subparsers(dest='operation',required=True)
    arg=commands.add_parser('aggregation')
    arg.add_argument('host_dir',type=Path)
    arg.add_argument('probe',type=Path)
    arg=commands.add_parser('history')
    for name in ('baseline','candidate','probe','out'):
        arg.add_argument(name,type=Path)
    args=parser.parse_args()
    if args.operation=='aggregation':
        aggregation(args.host_dir,args.probe)
    else:
        history(args.baseline,args.candidate,args.probe,args.out)
