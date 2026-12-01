"""AK-007: independent finite information-set oracle.
No production solver imports. Perfect-information defender coalition;
pure observation-based declarer policies. Maximal success subsets, not
PIMC votes or a claim about equilibrium mixed strategies.
"""
from functools import lru_cache
from itertools import combinations
from collections import Counter, defaultdict

RANKS = "AKQJT987"
SUITS = "SHDC"
def card(s):
    return SUITS.index(s[0])*8+RANKS.index(s[1])
def name(c):
    return SUITS[c//8]+RANKS[c%8]
def hand(s):
    cs=[card(c) for c in s.split()]
    assert len(set(cs))==len(cs)
    return sum(1<<c for c in cs)
def cards(h):
    return [c for c in range(32) if h>>c&1]

H=(hand("SQ S8 S7 HK HQ HT DQ D9 CQ CT"),
   hand("S9 HJ H9 DT D8 D7 CA CK CJ C7"),
   hand("SA SK SJ ST HA H8 H7 DA DK DJ"))
DEAD=hand("C9 C8")
HISTORY="HK H9 HA SA S7 S9 H7 HT HJ D7 DK D9 H8 HQ CA CQ C7 ST DJ DQ D8 CT CK SJ SK S8 DT DA SQ CJ".split()
DEC=2

def legal(h,t):
    if not t:
        return h
    return (h & (255<<(t[0]//8*8))) or (h&255) or h

def play(h,l,t,c):
    i=(l+len(t))%3
    assert legal(h[i],t)&(1<<c)
    hh=list(h)
    hh[i]^=1<<c
    t=t+(c,)
    if len(t)<3:
        return tuple(hh),l,t,0
    winner=min(range(3),key=lambda j:(0 if t[j]//8==0 else 1 if t[j]//8==t[0]//8 else 2,t[j]%8))
    l=(l+winner)%3
    return tuple(hh),l,(),int(l==DEC)

@lru_cache(None)
def dd(h,l,t):
    if not any(h):
        return 0
    i=(l+len(t))%3
    values=[]
    for c in cards(legal(h[i],t)):
        z,ll,tt,g=play(h,l,t,c)
        values.append(g+dd(z,ll,tt))
    return (max if i==DEC else min)(values)

def replay(h,seq):
    l=0;t=();taken=0;wins=Counter()
    for s in seq:
        h,l,t,g=play(h,l,t,card(s))
        taken+=g
        if not t:
            wins[l]+=1
    return h,l,t,taken,wins

def maximal(xs):
    # If policy P guarantees a superset, its subset is redundant for
    # every nonnegative distribution over worlds.
    out=[]
    for x in sorted(set(xs),key=lambda x:-x.bit_count()):
        if not any(x&y==x for y in out):
            out.append(x)
    return tuple(sorted(out))

def child(B,l,t,k,c):
    nxt=[]
    for j,h in B:
        if legal(h[(l+len(t))%3],t)&(1<<c):
            z,ll,tt,g=play(h,l,t,c)
            nxt.append((j,z))
    return frontier(tuple(nxt),ll,tt,k-g)

@lru_cache(None)
def frontier(B,l,t,k):
    # B: labelled feasible worlds at one public history.
    # Return inclusion-maximal sets of worlds in which one deterministic
    # strategy guarantees at least k further declarer tricks.
    U=sum(1<<j for j,_ in B)
    if k<=0:
        return (U,)
    if (sum(h.bit_count() for h in B[0][1])+len(t))//3<k:
        return (0,)
    i=(l+len(t))%3
    possible=defaultdict(list)
    for j,h in B:
        for c in cards(legal(h[i],t)):
            possible[c].append(j)
    if i==DEC:
        assert all(len(js)==len(B) for js in possible.values())
        return maximal(x for c in possible for x in child(B,l,t,k,c))
    # Every legal defensive response in a world must permit success.
    # Worlds where the response is impossible impose no constraint.
    out=(U,)
    for c,js in possible.items():
        absent=U^sum(1<<j for j in js)
        out=maximal(a&(b|absent) for a in out for b in child(B,l,t,k,c))
    return out

def main():
    assert all(h.bit_count()==10 for h in H)
    assert (H[0]|H[1]|H[2]|DEAD)==2**32-1
    h,l,t,taken,w=replay(H,HISTORY[:18])
    assert taken==4 and l==DEC and not t
    assert replay(H,HISTORY)[4]==Counter({0:3,1:1,2:6})
    worlds=[];groups=Counter();hist=defaultdict(Counter)
    for cs in combinations(cards(h[0]|h[1]),4):
        a=sum(1<<c for c in cs)
        b=(h[0]|h[1])^a
        if b&255:
            continue # second hand discarded rather than trump on trick 5
        orig=(H[0]^h[0]^a,H[1]^h[1]^b,H[2])
        z,ll,tt,g,_=replay(orig,HISTORY[:18])
        assert z==(a,b,h[2]) and (ll,tt,g)==(l,t,taken)
        length=1+(a&(255<<16)).bit_count()
        groups[length]+=1
        worlds.append((length,z))
        for c in cards(h[2]):
            q,j,u,inc=play(z,l,t,c)
            hist[name(c)][taken+inc+dd(q,j,u)]+=1
    assert groups==Counter({1:3,2:9,3:3})
    assert dict(hist)=={"SK":Counter({7:15}),"SJ":Counter({5:3,6:11,7:1}),"DA":Counter({6:3,7:12}),"DJ":Counter({6:12,7:3})}
    B=tuple((j,z) for j,(_,z) in enumerate(worlds))
    singleton=sum(1<<j for j,(n,_) in enumerate(worlds) if n==1)
    actual=next(j for j,(_,z) in enumerate(worlds) if z==h)
    expect={"SK":10,"SJ":1,"DA":12,"DJ":3}
    for c in cards(h[2]):
        f=child(B,l,t,3,c)
        pairs=sorted(set(((x&singleton).bit_count(),(x&~singleton).bit_count()) for x in f))
        assert max(x.bit_count() for x in f)==expect[name(c)]
        assert pairs=={"SK":[(0,3),(0,10),(3,0)],"SJ":[(0,1)],"DA":[(0,12)],"DJ":[(3,0)]}[name(c)]
        if name(c)=="DA":
            assert f==(sum(1<<j for j in range(15))^singleton,) and f[0]&(1<<actual)
        if name(c)=="DJ":
            assert f==(singleton,)
        print(name(c),"DD",dict(hist[name(c)]),"pure guaranteed subsets (singleton,other)",pairs)
    print("AK007 exact information-set frontier passed; no pure policy guarantees seven in all 15 worlds")

if __name__=="__main__":
    main()
