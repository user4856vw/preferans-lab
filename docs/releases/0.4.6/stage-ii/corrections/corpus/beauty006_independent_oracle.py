from functools import lru_cache
SUITS='SHDC'; RANKS='AKQJT987'
def card(s): return SUITS.index(s[0])*8+RANKS.index(s[1])
def mask(s): return sum(1<<card(c) for c in s.split())
# seat order W E S according to printed first trick
hands=tuple(map(mask,['SJ S9 HT H8 D9 CQ CJ','S8 S7 HK HQ DK DQ CA','SQ ST HA H7 DA D8 D7']))
assert all(x.bit_count()==7 for x in hands) and (hands[0]|hands[1]|hands[2]).bit_count()==21
S=255

def legal(h,t):
 if not t:return h
 suit=t[0]//8
 follow=h&(255<<(8*suit)); return follow or (h&S) or h

def play(h,l,t,c):
 a=(l+len(t))%3
 assert legal(h[a],t)&(1<<c), (a,c,h,t)
 new=list(h);new[a]^=1<<c;t=t+(c,)
 if len(t)<3:return tuple(new),l,t,0
 w=0
 for i in [1,2]:
  x,y=t[i],t[w]
  if x//8==y//8 and x<y or x//8==0 and y//8!=0:w=i
 w=(l+w)%3
 return tuple(new),w,(),int(w==1)

@lru_cache(None)
def solve(h,l,t):
 if not any(h):return 0
 a=(l+len(t))%3;m=legal(h[a],t);vals=[]
 while m:
  x=m&-m;m-=x;c=x.bit_length()-1
  q,k,v,g=play(h,l,t,c); vals.append(g+solve(q,k,v))
 return (max if a==1 else min)(vals)
print('root value',solve(hands,0,()),'cache',solve.cache_info())
for c in range(32):
 if hands[0]&(1<<c):
  q,k,v,g=play(hands,0,(),c);print(SUITS[c//8]+RANKS[c%8],g+solve(q,k,v))
for tail in ['DQ H7 D9 DK DA D8 H8 HQ HA HT HK','HQ D8 HT HK HA H7 H8 DQ D9 DK DA']:
 line='CJ CA SQ ST SJ S8 S9 S7 D7 CQ '+tail
 h,l,t=hands,0,();total=0
 try:
  for s in line.split():h,l,t,g=play(h,l,t,card(s));total+=g
  print(line, 'terminal',not any(h),'declarer',total)
 except AssertionError as e: print('invalid line',line,e)
