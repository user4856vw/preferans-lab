"""Static behavioral reconstruction of ordinary SmartPref 1.1.73 post-pickup order.
Uses the user's local APK tables; no privileged modes, misere, or actual opponent cards.
Returns possible outcomes, not an alleged reproduction of the application's RNG.
Python stable numeric sorting is an explicit assumption for ties. Not APK-validated.
"""
from dataclasses import dataclass
import argparse, itertools, json, math, random, statistics, time
from smartpref_b1_audit import read_table, rank_key

@dataclass(frozen=True)
class Drop:
    cards: tuple
    weight: float
    maxed: bool

class OrdinaryReference:
    def __init__(self, table): self.table=table
    def row(self, own, dead=(), lead=True):
        return self.table[rank_key(own)][rank_key(dead)][int(lead)]
    @staticmethod
    def suits(cards): return [sorted(r for s,r in cards if s==i) for i in range(4)]
    def initial_mode(self, cards, floor_mode):
        h=self.suits(cards); means=[self.row(x)['take_mean'] for x in h]
        v=[m+(len(x)-2 if len(x)>3 else 0) for m,x in zip(means,h)]
        order=sorted(range(4),key=lambda i:(-len(h[i]),-v[i],i)); best=order[0]
        if best<floor_mode:
            best=next((i for i in order if i>=floor_mode and v[order[0]]-v[i]<1),best)
        return 4 if all(m>=1 and x for m,x in zip(means,h)) and len(h[best])<4 else best
    def candidates(self,cards,mode):
        h=self.suits(cards); weights=[self.row(x)['take_mean']+2*(i==mode) for i,x in enumerate(h)]
        pairs=[((i,x[0]),(i,x[1])) for i,x in enumerate(h) if len(x)>=2]
        pairs += [((i,h[i][0]),(j,h[j][0])) for i,j in itertools.combinations(range(4),2) if h[i] and h[j]]
        # Original generation visits same-suit then cross-suit candidates for each suit.
        pairs.sort(key=lambda d:(d[0][0],d[1][0]))
        result=[]
        for d in pairs:
            dead=self.suits(d); affected={s for s,r in d}
            w=sum(weights[i]-self.row(h[i],dead[i])['take_mean'] for i in sorted(affected))
            result.append(Drop(d,w,any(weights[i]==len(h[i]) for i in affected)))
        return sorted(result,key=lambda d:d.weight)
    def filter(self,cards,mode,candidates,tight=True):
        if len(candidates)<=1:return list(candidates),list(candidates)
        h=self.suits(cards); w1,w2=[d.weight for d in candidates[:2]]
        tau=.75 if tight else min(1.,max(.85,w2-w1+.05))
        kept=[]
        for d in candidates:
            reject=(d.weight-w1>=tau or (w1==0 and d.weight>tau) or d.maxed
                    or (d.weight>tau and w1==0 and w2<tau/2 and tight)
                    or (d.weight>1 and w1<=1))
            reject |= any(s==mode or all(k in h[s] for k in range(r,8)) for s,r in d.cards)
            if not reject:kept.append(d)
        if not kept:kept=[candidates[0]]
        first=list(kept)
        if len(kept)>1:
            protected=[d for d in kept if d.weight>0 and any((len(h[s])<=2 and h[s][-1]>=6) or (len(h[s])==3 and h[s][1]>=5 and h[s][0]>=3) for s,r in d.cards)]
            rest=len(kept)-len(protected)
            cross=[d for d in protected if d.cards[0][0]!=d.cards[1][0]]
            remove=protected if rest>1 else (cross or [d for d in protected if d.cards[0][0]==d.cards[1][0]])
            if len(remove)<len(kept):
                for d in remove:
                    if len(kept)<=1:break
                    kept.remove(d)
        return first,kept
    def contract_values(self,twelve,discard,mode,ai,first,check10):
        # Explicit ordinary style 0 normal, 1 cautious, 2 aggressive.
        # In calc_final the aggressive style is initially evaluated as normal.
        if ai not in (0,1,2):raise ValueError('ordinary styles only')
        full=self.suits(twelve); d=self.suits(discard); h=self.suits([c for c in twelve if c not in discard])
        val=[0.,0.,0.]; adjusted=False; aces=0; best_take=0; weak=[]; trump_problem=False; trump_len=0
        giveaway=[len(x)-self.row(x,lead=False)['take_mean'] for x in full]+[0.]
        for s,x in enumerate(h):
            row=self.row(x,d[s]); p=row['take_weight']; mean=row['take_mean']; ace=7 in x
            maxv=max(i for i,w in enumerate(p) if w>33.3)
            minv=min(i for i,w in enumerate(p) if w>12.5)
            order=sorted(range(9),key=lambda i:-p[i]); a,b=order[:2]
            top=(a*p[a]+b*p[b])/(p[a]+p[b]); norm=min(top,mean); aggr=max(maxv,mean); cauc=min(minv,mean)
            ml=self.row(x,lead=True)['take_mean']; mn=self.row(x,lead=False)['take_mean']; mt=min(ml,mn); problem=ml!=mn
            if s==mode:trump_problem=problem;trump_len=len(x)
            if not adjusted:
                def adjust(q,style):
                    nonlocal adjusted
                    if q<giveaway[s] and (mt<1 or problem or (style==1 and not ace)):
                        q=max(0 if style==1 and not ace else (1 if mt>=1 else 0),q-1)
                        if q!=0:adjusted=True
                    return q
                norm=adjust(norm,0);aggr=adjust(aggr,2);cauc=adjust(cauc,1)
            if (minv>0 or maxv>0) and not ace and not(ai in (0,2) and minv==maxv and len(x)<=3):weak.append(norm)
            val[0]+=norm;val[1]+=cauc;val[2]+=aggr;best_take=max(best_take,a);aces+=ace
        before=tuple(val); rule='none'
        if check10 and ai==2 and val[ai]==10 and val[0]<10:val[ai]=math.floor(val[0]);rule='check10'
        elif mode<4 and ((giveaway[mode]>(.75 if ai==1 else 1.5 if ai==0 else 2.) and trump_problem) or trump_len<4) and val[ai]>6:val[ai]-=1;rule='trump'
        elif (best_take<4 and aces==0) or (best_take<2 and aces<2):val[ai]-=(2 if ai==1 else 1.5 if ai==0 else 1.);rule='aces'
        elif ai==2 and best_take<=4:val[ai]=val[0];rule='aggressive_best'
        elif ai==2 and val[0]<=val[2]-2:val[ai]-=1;rule='aggressive_gap'
        elif not first or sum(bool(x) for x in h)<3:
            if trump_problem and trump_len<6:
                reduce=min(1.,max([0.]+weak))
                for i,cutoff in ((2,8),(0,7),(1,6)):
                    if val[i]>cutoff:val[i]-=reduce
                rule='weak_suit'
        elif ((val[1]==7 and 7<val[0]<7.85) or (val[1]<7<val[0])):val[0]=7;rule='seven_cap'
        return val[ai],before,tuple(val),rule
    def nt(self,cards):
        n=0
        for x in self.suits(cards):
            unknown=[r for r in range(8) if r not in x]
            for r in range(7,-1,-1):
                if r in x:
                    if unknown and unknown.pop()>=r:break
                    n+=1
                elif unknown:break
        return n
    def outcomes(self,twelve,floor_level,floor_mode,ai,first,check10=False):
        if len(set(twelve))!=12 or any(s not in range(4) or r not in range(8) for s,r in twelve):raise ValueError('invalid twelve')
        if not 6<=floor_level<=10 or not 0<=floor_mode<=4 or ai not in (0,1,2):raise ValueError('invalid ordinary context')
        mode=self.initial_mode(twelve,floor_mode); cand=self.candidates(twelve,mode); f,kept=self.filter(twelve,mode,cand)
        if not kept:raise ValueError('empty candidates')
        choices=kept[:1] if len(kept)>1 and kept[0].weight==0 and kept[1].weight>.1 else kept
        out=[]
        for drop in choices:
            cards=[c for c in twelve if c not in drop.cards]; h=self.suits(cards); full=self.suits(twelve); tr=mode
            effective=0 if ai==2 else ai
            score,before,after,rule=self.contract_values(twelve,drop.cards,tr,effective,first,check10)
            all_aces=all(7 in x for x in h); all_trumps=tr<4 and len(full[tr])==8; nt=self.nt(cards)
            if (first or all_aces) and nt>=score and nt>=floor_level:
                tr=4;score,before,after,rule=self.contract_values(twelve,drop.cards,tr,effective,first,check10)
            level=math.floor(score) if ai==1 or score>=8 else math.floor(score+.5)
            if tr<4 and level>=9 and (7 not in h[tr] or len(full[tr])<=5):level-=1
            cap=10 if first or (tr==4 and nt==10) or all_aces or all_trumps else 9
            level=min(cap,max(level,floor_level))
            if tr<floor_mode and level==floor_level:level+=1
            # No surrender/give_up or debug paths; illegal output is exposed, not repaired.
            legal=6<=level<=10 and (level>floor_level or (level==floor_level and tr>=floor_mode))
            out.append(dict(discard=drop.cards,mode=tr,level=level,legal=legal,raw=score,rule=rule))
        return dict(initial_mode=mode,generated=len(cand),after_first=len(f),after_second=len(kept),outcomes=out)

def audit(apk,n=1000):
    table=read_table(apk,'weight_table'); ref=OrdinaryReference(table)
    count=0
    for own,sub in table.items():
        o=set(map(int,own)) if own!='N' else set()
        for dead,rows in sub.items():
            d=set(map(int,dead)) if dead!='N' else set()
            for i,r in enumerate(rows):
                z=ref.row(o-d,d,bool(i))
                assert all(r[k]==z[k] for k in ('take_mean','drop_mean','take_weight','drop_weight'));count+=1
    assert count==18944
    rng=random.Random(20261205); deck=list(itertools.product(range(4),range(8)))
    hs=[rng.sample(deck,12) for _ in range(n)]; results=[]; elapsed=[]; illegal=0; rules={}
    for i,h in enumerate(hs):
        t=time.perf_counter();q=ref.outcomes(h,6+i%3,i%5,i%3,bool(i%2));elapsed.append(time.perf_counter()-t)
        assert 1<=len(q['outcomes'])<=q['after_second']<=q['after_first']<=q['generated']<=10
        for o in q['outcomes']:
            assert len(set(o['discard']))==2 and set(o['discard'])<=set(h)
            illegal+=not o['legal'];rules[o['rule']]=rules.get(o['rule'],0)+1
        results.append(q)
    print(json.dumps(dict(overlap_records_checked=count,holdings=n,generated_mean=statistics.mean(q['generated'] for q in results),first_filter_mean=statistics.mean(q['after_first'] for q in results),second_filter_mean=statistics.mean(q['after_second'] for q in results),multiple_outcomes=sum(len(q['outcomes'])>1 for q in results),illegal_outcomes=illegal,rules=rules,median_us=1e6*statistics.median(elapsed),p95_us=1e6*sorted(elapsed)[int(.95*n)-1]),indent=2))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('apk');p.add_argument('--n',type=int,default=1000);a=p.parse_args();audit(a.apk,a.n)
