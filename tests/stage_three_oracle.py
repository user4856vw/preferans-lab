#!/usr/bin/env python3
"""Independent Stage III checks. Exhaustive partitions use ordinary combinations and replay legality."""
import argparse
from collections import Counter
import itertools
import json
import math
from pathlib import Path
import random
import subprocess


def mask(cards):
    return sum(1 << c for c in cards)


def cards(bits):
    return tuple(c for c in range(32) if bits & 1 << c)


def legal(hand, table, trump):
    lead = {c for c in hand if table and c // 8 == table[0] // 8}
    trumps = {c for c in hand if table and trump != 4 and c // 8 == trump}
    return lead or trumps or set(hand)


def info(actor, first, own, unseen, remaining, forbidden=(0, 0, 0), table=(), trump=4, misere=0, declarer=0):
    return (actor, first, declarer, trump, misere, mask(own), mask(unseen), *remaining, *forbidden, len(table), *table)


def partitions(case):
    actor, first, declarer, trump, misere, own, unseen, *tail = case
    remaining, excluded, length, table = tail[:3], tail[3:6], tail[6], tail[7:]
    if not (0 <= actor < 3 and 0 <= first < 3 and 0 <= declarer < 3 and 0 <= trump <= 4 and
            (not misere or trump == 4) and length < 3 and len(table) == length and all(0 <= c < 32 for c in table)):
        return set()
    public = set(table)
    if len(public) != length or mask(public) & (own | unseen) or own & (unseen | excluded[actor]):
        return set()
    if any(not 0 <= n <= 10 for n in remaining) or own.bit_count() != remaining[actor]:
        return set()
    n = [remaining[p] + ((p-first) % 3 < length) for p in range(3)]
    if not n[0] == n[1] == n[2] <= 10:
        return set()
    a, b = [p for p in range(3) if p != actor]
    unknown = set(cards(unseen))
    if not 0 <= len(unknown)-remaining[a]-remaining[b] <= 2:
        return set()
    valid = set()
    for ha in itertools.combinations(sorted(unknown), remaining[a]):
        for hb in itertools.combinations(sorted(unknown-set(ha)), remaining[b]):
            hand = [set(), set(), set()]
            hand[actor], hand[a], hand[b] = set(cards(own)), set(ha), set(hb)
            if any(mask(hand[p]) & excluded[p] for p in range(3)):
                continue
            if all(c in legal(hand[(first+i) % 3] | {c}, table[:i], trump) for i, c in enumerate(table)):
                valid.add(tuple(mask(h) for h in hand))
    return valid


def encode(kind, inputs):
    return kind + ' ' + ' '.join(map(str, inputs))


def fixtures():
    randomizer = random.Random(4632102)
    result = {
        'invalid-capacity-no-table': info(0, 0, [0], [1, 2, 3], [1, 1, 2]),
        'invalid-capacity-partial': info(1, 0, [8, 24], [0, 2], [1, 2, 1], table=[1]),
        'invalid-seat': info(3, 0, [0], [1, 2], [1, 1, 1]),
        'negative-capacity': info(0, 0, [0], [1, 2], [1, -1, 1]),
        'narrowing-capacity': info(0, 0, [0], [1, 2], [1, 256, 1]),
        'invalid-card': info(1, 0, [1], [2], [0, 1, 1], table=[32]),
        'duplicate-table': info(2, 0, [1, 3], [2, 4], [1, 1, 2], table=[5, 5]),
        'impossible-voids': info(0, 0, [0], [1, 2], [1, 1, 1], forbidden=(0, 6, 6)),
        'singleton': info(0, 0, [0], [1, 2], [1, 1, 1], forbidden=(0, 4, 2)),
        'simultaneous-public-voids': info(2, 0, [0, 9], [1, 10, 11, 12], [1, 1, 2],
            forbidden=(0, 1 << 10, 0), table=[7, 24], trump=2),
        'two-support': info(0, 0, [0, 8], [1, 2, 3, 4], [2, 2, 2], forbidden=(0, 16, 2)),
        'six-support': info(0, 0, [0, 8], [1, 2, 3, 4], [2, 2, 2]),
    }
    for i in range(180):
        n = 1 + i % 4
        first = i % 3
        length = i // 4 % 3
        actor = (first+length) % 3
        trump = i // 12 % 5
        deck = randomizer.sample(range(32), 3*n+2)
        hands = [set(deck[p*n:(p+1)*n]) for p in range(3)]
        table = []
        for j in range(length):
            seat = (first+j) % 3
            played = min(legal(hands[seat], table, trump))
            hands[seat].remove(played)
            table.append(played)
        remaining = list(map(len,hands))
        unseen = set.union(*(hands[p] for p in range(3) if p != actor)) | set(deck[3*n:3*n+i%3])
        forbidden = [mask(randomizer.sample(sorted(unseen-hands[p]), min(i%4,len(unseen-hands[p]))))
                     if p != actor else 0 for p in range(3)]
        result[f'generated-{i:03d}'] = info(actor, first, hands[actor], unseen, remaining, forbidden,
                                          table, trump, int(trump == 4 and i % 2), i // 3 % 3)
    return result


class Checker:
    def __init__(self, binary):
        self.binary = str(binary)
        self.records = []

    def call(self, commands, timeout=180):
        result = subprocess.run([self.binary], input='\n'.join(commands)+'\n', encoding='utf-8',
                                capture_output=True, timeout=timeout, check=True)
        return [json.loads(line) for line in result.stdout.splitlines()], result.stderr

    def verify(self, group, name, actual, expected):
        self.records.append(dict(group=group, id=name, result='pass' if actual == expected else 'fail',
                                 expected=expected, observed=actual))


def allocation_checks(check):
    cases = fixtures()
    large = {
        'maximum-full-support': (info(0,0,range(10),range(10,32),[10,10,10]), math.comb(22,10)*math.comb(12,10)),
        'five-forbidden-from-first-opponent': (info(0,0,range(10),range(10,32),[10,10,10],
                                                    (0,mask(range(10,15)),0)),math.comb(17,10)*math.comb(12,10)),
        'ten-required-in-first-opponent': (info(0,0,range(10),range(10,32),[10,10,10],
                                             (0,mask(range(20,32)),0)),math.comb(12,10)),
    }
    commands = [encode('allocation', x) for x in cases.values()]
    commands += [encode('allocation', x) for x, _ in large.values()]
    obs, stderr = check.call(commands)
    assert len(obs) == len(commands)
    for (name, x), actual in zip(cases.items(), obs):
        expected = partitions(x)
        if expected and len(expected) <= 2000:
            world_list = [] if actual is None else list(map(tuple, actual['worlds']))
            check.verify('allocations',name,
                         None if actual is None else [actual['support'],len(world_list),len(set(world_list)),
                                                       len(expected-set(world_list)),len(set(world_list)-expected),
                                                       actual['rejects_end'],actual['rejects_max']],
                         [len(expected)]*3+[0,0,1,1])
        elif expected:
            check.verify('allocations',name,actual and actual['support'],len(expected))
        else:
            check.verify('allocations',name,actual,None)
    for (name,(x,n)),actual in zip(large.items(),obs[len(cases):]):
        check.verify('allocations',name,actual and actual['support'],n)
    forced, stderr = check.call([encode('estimate',(*cases['invalid-capacity-no-table'],3,0,0))])
    check.verify('allocations','malformed-forced-decision',forced[0],None)


def isolation_checks(check):
    commands, truth = [], []
    for name, x in fixtures().items():
        if not name.startswith('generated'):
            continue
        possibilities = sorted(partitions(x))
        if len(possibilities) < 2:
            continue
        for method in (0,1):
            commands.append(encode('isolate',(*x,7,931,method,*possibilities[0],*possibilities[-1])))
            truth.append((name+f'-{method}',len(possibilities)))
    observed, stderr = check.call(commands)
    assert len(observed) == 2*len(commands), stderr
    for i,(name, expected_support) in enumerate(truth):
        first, second = observed[2*i:2*i+2]
        check.verify('isolation',name,second,first)
        check.verify('isolation',name+'-support',first and first['support'],expected_support)



def sampling_checks(check):
    assess, _ = check.call([encode('estimate', (*fixtures()['six-support'], budget, 109, mode))
                           for mode in (0,1) for budget in (5,6,7)])
    for i,row in enumerate(assess):
        mode,budget = i//3, 5+i%3
        expected = budget if mode else min(budget,6)
        check.verify('sampling', f'denominator-{mode}-{budget}',
                     [row['denom'],len(row['worlds']),row['unique'],len({tuple(p) for p in row['worlds']})],
                     [expected,expected,row['unique'] if mode else expected,row['unique'] if mode else expected])
        check.verify('sampling',f'report-bounds-{mode}-{budget}',
                     all(0 <= total <= 2*expected and 0 <= votes <= expected and 0 <= zero <= expected
                         for _,total,votes,zero in row['estimates']),True)
    # Fixed before execution: six standard deviations for each of 15 + 6 + 101 + 20 + 10 cells.
    designs = [(6,2,0,30000),(101,9,180000,30000),(2**64-1,1024,719,3)]
    result, _ = check.call([encode('sample', row) for row in designs])
    for (n,k,seed,count),draws in zip(designs,result):
        check.verify('sampling',f'distinct-{n}',sum(d==sorted(set(d)) and len(d)==k and
                     all(0<=r<n for r in d) for d in draws),count)
        if n>10000:
            continue
        inclusion = Counter(r for draw in draws for r in draw)
        subsets = Counter(tuple(draw) for draw in draws)
        pairs = Counter(pair for draw in draws for pair in itertools.combinations(draw,2))
        def cell(name, observed, p):
            expected,pop_sd = count*p, math.sqrt(count*p*(1-p))
            z=(observed-expected)/pop_sd
            check.records.append(dict(group='sampling',id=f'{n}-{name}',n=n,k=k,runs=count,
                starting_seed=seed,expected=expected,observed=observed,z=z,limit=6, result='pass' if abs(z)<=6 else 'fail'))
        for rank in range(n):
            cell(f'inclusion-{rank}',inclusion[rank],k/n)
        if n == 6:
            for pair in itertools.combinations(range(n),2):
                cell(f'subset-{pair}',subsets[pair],1/math.comb(n,k))
        else:
            for r in range(20):
                cell(f'pair-{r}',pairs[(r,r+32)],k*(k-1)/(n*(n-1)))
            for r in range(0,100,10):
                # Presence inside a ten-rank bucket yields one Bernoulli trial per run.
                cell(f'bucket-{r}',sum(any(r<=v<r+10 for v in draw) for draw in draws),
                     1-math.comb(n-10,k)/math.comb(n,k))


def objectives(check):
    # Exact per-world trick counts. All tied optimum cards receive a vote.
    cases = [
        ('votes-diverge-from-expectation',0,0,[[2,2,0],[1,1,3],[0,0,1]]),
        ('tied-world-and-aggregate',0,0,[[2,0],[0,2],[0,0]]),
        ('ordinary-defender-minimizes',1,0,[[0,0,4],[1,1,1],[2,2,2]]),
        ('misere-declarer-minimizes-not-zero-odds',0,1,[[0,0,4],[1,1,1],[2,2,2]]),
        ('misere-defender-maximizes',2,1,[[0,0,4],[1,1,1],[2,2,2]]),
        ('mean-not-threshold-success',0,0,[[6,0,0],[5,5,5],[2,2,2]]),
    ]
    commands, expected = [], []
    for name,seat,misere,values in cases:
        minimize = (seat == 0) == bool(misere)
        best = [min(v) if minimize else max(v) for v in zip(*values)]
        votes = [sum(a==b for a,b in zip(row,best)) for row in values]
        means = [sum(row)/len(row) for row in values]
        expected.append([votes.index(max(votes)),means.index(min(means) if minimize else max(means))])
        commands.append(encode('objective',[seat,misere,*itertools.chain.from_iterable(zip(votes,means))]))
    result,_ = check.call(commands)
    for (name,*_), actual, want in zip(cases,result,expected):
        check.verify('objectives',name,actual,want)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('probe',type=Path)
    parser.add_argument('report',type=Path)
    parser.add_argument('--groups',nargs='+',choices=['allocations','isolation','sampling','objectives'],
                        default=['allocations','isolation','sampling','objectives'])
    args=parser.parse_args()
    check = Checker(args.probe)
    for name,fn in [('allocations',allocation_checks),('isolation',isolation_checks),
                    ('sampling',sampling_checks),('objectives',objectives)]:
        if name in args.groups:
            fn(check)
    args.report.write_text(json.dumps(check.records,indent=2)+'\n')
    results=Counter(r['result'] for r in check.records)
    for group in sorted({r['group'] for r in check.records}):
        print(group, dict(Counter(r['result'] for r in check.records if r['group']==group)))
    for row in check.records:
        if row['result']=='fail':
            print('FAIL',row['id'],row['expected'],row['observed'])
    print('TOTAL',dict(results))
    return int(results['fail']>0)


if __name__ == '__main__':
    raise SystemExit(main())
