// AK-B-007, pp.178-179. Four-person Piter Skak, not three-player raspas.
#include "competitive.hpp"
#include <iostream>
#include <iomanip>
#include <random>
#include <array>
#include <algorithm>
#include <numeric>
#include <bit>
#include <vector>
#include <stdexcept>
#include <tuple>
using namespace pref;
namespace c=pref::competitive;
void check(bool x,const char* s){if(!x)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return 8*a+b;}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask first=hand({"SA","S8","S7","CJ","CT","C9","C8","DK","DT","D7"});
const Mask hero=hand({"SK","ST","S9","CA","DA","DJ","HQ","H9","H8","H7"});
const Mask third=hand({"SQ","SJ","CK","C7","D9","D8","HA","HK","HJ","HT"});
const Mask talon=hand({"CQ","DQ"});
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
std::vector<Mask> pairs(Mask h){std::vector<Mask> v;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)v.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));return v;}
TableDeal make(Mask t,Mask f){TableDeal d;d.leader=0;d.talon=t;d.hands={f,hero,~(hero|t|f)};check(std::popcount(t)==2&&std::popcount(f)==10&&std::popcount(d.hands[2])==10&&!(f&(hero|t))&&!(hero&t),"deal inventory");return d;}
bool completion(Position p,std::array<int,3> count,std::vector<int>& path){
 constexpr std::array<int,3> goal{2,5,3};
 for(int s=0;s<3;++s)if(count[s]>goal[s])return false;
 if(!(p.hand[0]|p.hand[1]|p.hand[2]))return count==goal;
 for(Mask m=legal(p);m;m&=m-1){int x=std::countr_zero(m);auto [q,g]=play(p,x);auto n=count;if(q.table.empty())++n[q.leader];path.push_back(x);if(completion(q,n,path))return true;path.pop_back();}
 return false;
}
// Dealer is a fourth scoring seat, not an ordinary player on subsequent tricks.
// First two rounds are led by ordered talon cards; first hand plays first.
// talon[round] participates in winner determination.
struct R4{
 std::array<Mask,3> h;std::array<int,2> t;int l=0,r=0;std::vector<int> tab;std::array<int,4> count{};
 int actor()const{return (l+int(tab.size()))%3;}
 int led()const{return r<2?t[r]/8:tab.empty()?-1:tab[0]/8;}
 Mask moves()const{Mask m=h[actor()];int s=led();Mask f=s<0?0:m&(255u<<(8*s));return f?f:m;}
 void playcard(int x){check(r<10&&(moves()&bit(x)),"R4 illegal");int s=led();if(s<0)s=x/8;h[actor()]^=bit(x);tab.push_back(x);
  if(tab.size()==3){int best=r<2?t[r]:tab[0],w=r<2?3:l;for(int j=0;j<3;++j)if(tab[j]/8==s&&tab[j]<best){best=tab[j];w=(l+j)%3;}++count[w];++r;tab.clear();l=r<=2?0:w;check(l<3,"dealer cannot lead after talon");}
 }
};
R4 rstart(const TableDeal& d,bool reverse){auto a=std::countr_zero(d.talon),b=std::countr_zero(d.talon&~bit(a));return {d.hands,{reverse?b:a,reverse?a:b}};}
// A policy sees own remaining hand, led suit and current trick (including
// the currently exposed talon card), never the unrevealed talon or others.
int rmove(Mask own,int led,int current,const std::vector<int>& tab,int policy){
 Mask m=led<0?own:own&(255u<<(8*led));if(!m)m=own;
 int w=current;for(auto x:tab)if(x/8==led&&(w<0||x<w))w=x;
 int best=-1;std::tuple<int,int,int> score{-1,-100,-100};
 for(;m;m&=m-1){int x=std::countr_zero(m);bool loses=w>=0&&(x/8!=led||x>w);int r=x%8;
  // When able to duck, shed highest losing card (policy0) or lowest (1).
  // Otherwise play lowest. On own lead prefer low card; policy1 also
  // prefers shorter suit among equal ranks. No tuning to this fixture.
  auto q=std::tuple{int(loses),loses&&policy==0?7-r:r,policy==1?-std::popcount(own&(255u<<(8*(x/8)))):0};
  if(best<0||q>score){best=x;score=q;}}
 check(best>=0,"R4 policy");return best;
}
std::array<int,4> rgame(const TableDeal& d,bool rev,int policy){auto r=rstart(d,rev);while(r.r<10){int exposed=r.r<2?r.t[r.r]:-1;int x=rmove(r.h[r.actor()],r.led(),exposed,r.tab,policy);r.playcard(x);}
 check(std::accumulate(r.count.begin(),r.count.end(),0)==10,"R4 count");return r.count;}
Mask draw(Mask pool,int n,std::mt19937_64& rng){std::vector<int> a;for(Mask m=pool;m;m&=m-1)a.push_back(std::countr_zero(m));Mask x=0;for(int j=0;j<n;++j){std::uniform_int_distribution<int> p(j,int(a.size())-1);std::swap(a[j],a[p(rng)]);x|=bit(a[j]);}return x;}
struct Plan{int mode;Mask dead;int made=-1,total=-1;};
Plan select(Mask t,const std::array<Mask,4>& train){
 // Two distinct strength-ranked discards per mode, fixed before training.
 // Maximize sampled probability of making six, then expected tricks.
 // No real concealed allocation is accepted by this interface.
 Plan best{0,0};auto ds=pairs(hero|t);
 for(int m=0;m<5;++m){auto a=ds;std::sort(a.begin(),a.end(),[&](Mask x,Mask y){int u=c::strength((hero|t)&~x,m),v=c::strength((hero|t)&~y,m);return u!=v?u>v:x<y;});
  for(unsigned j=0;j<2;++j){int made=0,total=0;for(auto f:train){int x=optimized(c::contract(make(t,f),1,c::rank(6,m),a[j]));made+=x>=6;total+=x;}
   if(std::pair{made,total}>std::pair{best.made,best.total})best={m,a[j],made,total};}}
 return best;
}
void historical(){
 auto d=make(talon,first);check(d.hands[2]==third,"full inventory");
 auto a=c::replay_auction(0,{c::pass,0,c::pass});check(a.finished&&a.owner==1&&a.contract_allowed(c::rank(6,1)),"historical auction");
 unsigned compatible=0,legal_prefix=0;
 for(int m=0;m<5;++m){int best=-1,made=0;Mask bd=0;for(auto dead:pairs(hero|talon)){auto p=c::contract(d,1,c::rank(6,m),dead);int t=optimized(p);made+=t>=6;if(t>best){best=t;bd=dead;}
  if(m!=1)continue;
  std::array<int,3> n{};bool ok=true;
  for(auto s:{"CT","CA","C7","DJ","D8","DK","D7","DA","D9","DQ","HT","DT","HA","S7","H7"}){int x=card(s);if(!(legal(p)&bit(x))){ok=false;break;}auto [q,g]=play(p,x);p=q;if(p.table.empty())++n[p.leader];}
  if(!ok)continue;++legal_prefix;check(n==std::array<int,3>{1,2,2},"historical prefix count");
  int opt=optimized(p);check(opt==optimized_uncached(p),"historical prefix solver mismatch");
  std::vector<int> path;if(completion(p,n,path)){++compatible;std::cout<<"COMPATIBLE {\"dead\":"<<dead<<",\"root\":"<<t<<",\"prefix_dd_total\":"<<2+opt<<",\"completion\":";arr(path);std::cout<<"}\n";}
 }
 check(best==std::array<int,5>{5,4,4,4,4}[m]&&made==0,"historical denomination maximum");
 check(best==optimized_uncached(c::contract(d,1,c::rank(6,m),bd)),"best discard crosscheck");std::cout<<"MAX ["<<m<<","<<best<<","<<made<<","<<bd<<"]\n";}
 check(legal_prefix==21&&compatible==8,"discard ambiguity");
 auto r=rstart(d,true); // CQ then DQ. Text says CK but picture has CQ.
 for(auto s:{"C8","CA","CK","DT","DJ","D8","C9","DA","C7"})r.playcard(card(s));
 check(r.count==std::array<int,4>{1,1,0,1}&&r.actor()==0,"R4 prefix");
 // Alternative spade branch: full-information cooperative opposition
 // minimizes hero's safety (misere objective). This is a conservative
 // upper bound on hero's additional tricks, not three-way equilibrium.
 for(auto lead:{"S7","S8"}){auto q=r;q.playcard(card(lead));q.playcard(card("S9"));q.playcard(card("SQ"));
  Position p;p.hand=q.h;p.declarer=1;p.leader=q.l;p.trump=4;p.misere=true;validate(p);
  int x=optimized(p);check(x==optimized_uncached(p),"alternative crosscheck");std::cout<<"SPADE_BRANCH ["<<card(lead)<<","<<q.count[1]<<","<<x<<"]\n";}
 for(auto s:{"D7","SK","D9","SQ","S8","ST","SJ","S7","S9","HA","SA","HQ","HK","DK","H9","HJ","CJ","H8","HT","CT","H7"})r.playcard(card(s));
 check(r.count==std::array<int,4>{1,1,7,1},"R4 historical witness");std::cout<<"R4_WITNESS ";arr(r.count);std::cout<<"\n";
}
int main(){
 std::cout<<std::setprecision(12);historical();
 // Independent unconditional public-view pilot. Talon known ONLY after bid,
 // and post-pickup selection uses four independent hypothetical partitions.
 // Held-out allocation drawn from separate RNG. Same actual simulated
 // deal for forced bid and forced all-pass branches. Not auction inference.
 std::mt19937_64 outer(202612050178007ULL),inner(202612050179007ULL);
 for(unsigned i=0;i<48;++i){
  Mask t=draw(~hero,2,outer),f=draw(~(hero|t),10,outer);auto d=make(t,f);std::array<Mask,4> train{};for(auto& x:train)x=draw(~(hero|t),10,inner);
  auto p=select(t,train);int dd=optimized(c::contract(d,1,c::rank(6,p.mode),p.dead));
  auto a=c::Auction(0);bool firstpass=c::bid_bot(a,d.hands[0])==c::pass;a.say(c::pass);
  auto b=a;b.say(c::pass);bool thirdpass=c::bid_bot(b,d.hands[2])==c::pass;
  a.say(0);bool third_after_bid=c::bid_bot(a,d.hands[2])==c::pass;
  bool reverse=bool(outer()&1);auto r0=rgame(d,reverse,0),r1=rgame(d,reverse,1);
  // Piter mountain only, one fixed whister, no pool closure.
  int mhero=68+4*std::max(0,6-dd),mthird=70+2*std::max(0,4-(10-dd));
  std::cout<<"PILOT {\"id\":"<<i<<",\"talon\":"<<t<<",\"first\":"<<f<<",\"mode\":"<<p.mode<<",\"discard\":"<<p.dead<<",\"dd\":"<<dd<<",\"bid_mountain\":["<<70<<","<<mhero<<","<<mthird<<"],\"first_pass_proxy\":"<<firstpass<<",\"third_pass_proxy\":"<<thirdpass<<",\"third_after_bid_proxy\":"<<third_after_bid<<",\"raspas0\":";arr(r0);std::cout<<",\"raspas1\":";arr(r1);std::cout<<"}\n";
 }
 std::cout<<"AK-B-007 PASS\n";
}
