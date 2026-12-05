// AK-B-008: Kaplun pp.180-181. Exact allocation counts and bounded DD pilot.
#include "competitive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return 8*a+b;}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask first=hand({"SK","SQ","SJ","ST","S8","CQ","CT","D8","D7","H9"});
const Mask hero=hand({"SA","HA","DA","DK","DQ","DJ","D9","C9","C8","C7"});
const Mask third=hand({"S9","S7","CA","CK","CJ","HK","HQ","HJ","HT","H8"});
const Mask talon=hand({"DT","H7"}),unseen=~hero,clubs=Mask(255)<<24,hearts=Mask(255)<<8,diamonds=Mask(255)<<16,spades=255;
const Mask ak=hand({"CA","CK"}),strong=hand({"SK","SQ","SJ","ST"}),useful=(diamonds&~hero)|bit(card("SK"));
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
std::vector<Mask> pairs(Mask h){std::vector<Mask> v;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)v.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));return v;}
TableDeal make(Mask t,Mask h3){TableDeal d;d.leader=0;d.talon=t;d.hands={~(hero|t|h3),hero,h3};check(std::popcount(t)==2&&std::popcount(h3)==10&&std::popcount(d.hands[0])==10&&!(h3&(hero|t))&&!(hero&t),"deal");return d;}
int value(Position p){int x=optimized(p);check(x==optimized_uncached(p),"solver differential");return x;}
int afterlead(Position p,int x){auto [q,g]=play(p,x);return g+optimized(q);}
std::array<int,3> pv(Position p){std::array<int,3> tr{};while(p.hand[0]|p.hand[1]|p.hand[2]){int target=optimized(p);bool ok=false;
 for(Mask m=legal(p);m;m&=m-1){auto [q,g]=play(p,std::countr_zero(m));if(g+optimized(q)!=target)continue;if(q.table.empty())++tr[q.leader];p=q;ok=true;break;}check(ok,"principal variation");}return tr;}
int score3(const c::Ledger& l,int co){return 10*((co==2?2:1)*(2*l.pool[1]-l.pool[0]-l.pool[2])+l.mountain[0]+l.mountain[2]-2*l.mountain[1])+3*(l.whists[1][0]+l.whists[1][2]-l.whists[0][1]-l.whists[2][1]);}
void historical(){
 auto d=make(talon,third);check(d.hands[0]==first,"inventory");
 c::Auction a(0);a.say(-1);a.say(0);
 for(int b=1;b<=8;++b){a.say(b);if(b<8)a.say(b);}
 check(a.turn==1&&a.high==c::rank(7,1)&&a.owner==2,"auction choice");
 auto pass=a;pass.say(-1);check(pass.finished&&pass.owner==2,"pass counterfactual");
 a.say(8);a.say(-1);check(a.finished&&a.owner==1&&a.contract_allowed(c::rank(8,2))&&a.contract_allowed(c::rank(7,4)),"actual auction");
 for(auto cfg:std::array<std::array<int,3>,3>{{{1,8,2},{1,7,4},{2,7,1}}}){
  auto [dec,lev,mode]=cfg;int best=-1,n=0,bestLead=-1,nlead=0;std::vector<Mask> ds;
  for(auto dead:pairs(d.hands[dec]|talon)){auto p=c::contract(d,dec,c::rank(lev,mode),dead);int t=optimized(p);n+=t>=lev;if(t>best){best=t;ds.clear();}if(t==best)ds.push_back(dead);
   if(dec==1){int v=afterlead(p,card("CT"));bestLead=std::max(bestLead,v);nlead+=v>=lev;}
  }
  check(!ds.empty(),"discard set");check(value(c::contract(d,dec,c::rank(lev,mode),ds.front()))==best,"root max");
  std::cout<<"HIST ["<<dec<<","<<lev<<","<<mode<<","<<best<<","<<n<<","<<bestLead<<","<<nlead<<","<<ds.size()<<"]\n";
  if(dec==1&&mode==2)check(best>=8&&bestLead>=8,"historical 8D makeable with recorded lead");
  if(dec==2)for(auto dead:ds){auto p=c::contract(d,dec,c::rank(lev,mode),dead);auto tr=pv(p);check(tr[2]==best&&tr[0]+tr[1]+tr[2]==10,"PV count");std::cout<<"COUNTER_PV ["<<dead<<","<<tr[0]<<","<<tr[1]<<","<<tr[2]<<"]\n";}
 }
 for(int co=0;co<3;++co)for(unsigned w:{1u,4u,5u})for(int a=0;a<=2;++a){
  int s=score3(c::settlement(1,c::rank(8,2),w,{a,8,2-a},true,static_cast<c::Convention>(co)),co);
  std::cout<<"SCORE_BID ["<<co<<","<<w<<","<<a<<","<<s<<"]\n";
 }
 for(int co=0;co<3;++co)for(unsigned w:{2u,3u})for(int t:{7,8}){
  int s=score3(c::settlement(2,c::rank(7,1),w,{8-t,2,t},true,static_cast<c::Convention>(co)),co);
  std::cout<<"SCORE_PASS ["<<co<<","<<w<<","<<t<<","<<s<<"]\n";
 }
}
// Ordered hidden world = third ten, then talon two out of remaining twelve.
// Every world has same mass; no actual opponent holdings used in constraints.
struct Counts{uint64_t worlds=0,risk=0,hit=0,blank=0;std::vector<Mask> h3;};
std::array<Counts,3> cs;
uint64_t choose2(int n){return uint64_t(n)*(n-1)/2;}
uint64_t comb2(int n,int k){return k==0?1:k==1?n:choose2(n);}
bool model(Mask x,int m){
 if(!m)return true;int h=std::popcount(x&hearts);if(h!=5&&h!=6)return false;
 return (x&ak)==ak||(m==1?std::popcount(x&spades)>=4:(x&strong)==strong);
}
void add(Mask x){
 int n=std::popcount(x&clubs),other=5-n,u=std::popcount(useful&~x);uint64_t risk=0;
 for(int k=0;k<=2;++k)if(k<=other&&2-k<=12-other&&std::max(n,other-k)>=4)risk+=comb2(other,k)*comb2(12-other,2-k);
 for(int m=0;m<3;++m)if(model(x,m)){auto& z=cs[m];z.h3.push_back(x);z.worlds+=66;z.risk+=risk;z.hit+=66-choose2(12-u);if((x&clubs)==bit(card("CA")))z.blank+=66;}
}
void enumerate(Mask left,int need,Mask x){
 if(!need){add(x);return;}while(std::popcount(left)>=need){auto b=bit(std::countr_zero(left));left^=b;enumerate(left,need-1,x|b);}
}
Mask draw(Mask h,std::mt19937_64& rng){auto p=pairs(h);return p[std::uniform_int_distribution<size_t>(0,p.size()-1)(rng)];}
// Explicit limited improvement strategy: keep original seven winners; retain
// only purchased diamond(s) or SK, discarding lowest original club(s).
// Does not use sampled or real opposing hands and is not optimal discard.
Mask improved(Mask t){Mask keep=t&useful,dead=t&~keep;for(int n=std::popcount(keep);n>0;--n){Mask low=hero&clubs&~dead;check(low,"no club to discard");dead|=bit(31-std::countl_zero(low));}check(std::popcount(dead)==2,"improved discard");return dead;}
void pilot(){
 enumerate(unseen,10,0);
 constexpr std::array<uint64_t,3> expected{42678636,865788,448140},risk{8984976,309148,54740},hit{14410980,400596,207084};
 for(int m=0;m<3;++m){auto& z=cs[m];check(z.worlds==expected[m]&&z.risk==risk[m],"exact count regression");
  std::cout<<"EXACT ["<<m<<","<<z.worlds<<","<<z.risk<<","<<z.hit<<","<<z.blank<<"]\n";
  std::mt19937_64 rng(202612050180008ULL+m);constexpr int N=128;int f0=0,f1=0,r=0,fr=0,fnr=0,up=0,down=0;std::array<int,11> h0{},h1{};
  for(int i=0;i<N;++i){
   Mask x=z.h3[std::uniform_int_distribution<size_t>(0,z.h3.size()-1)(rng)],t=draw(unseen&~x,rng);auto d=make(t,x);bool danger=std::max(std::popcount(d.hands[0]&clubs),std::popcount(x&clubs))>=4;
   auto p0=c::contract(d,1,c::rank(7,4),t),p1=c::contract(d,1,c::rank(7,4),improved(t));
   int a=optimized(p0),b=optimized(p1);if(i==0){check(a==optimized_uncached(p0)&&b==optimized_uncached(p1),"pilot differential");}
   ++h0[a];++h1[b];r+=danger;f0+=a<7;f1+=b<7;fr+=danger&&a<7;fnr+=!danger&&a<7;up+=b>a;down+=b<a;
   std::cout<<"DRAW ["<<m<<","<<i<<","<<x<<","<<t<<","<<danger<<","<<a<<","<<b<<"]\n";
  }
  std::cout<<"PILOT ["<<m<<","<<N<<","<<r<<","<<f0<<","<<f1<<","<<fr<<","<<fnr<<","<<up<<","<<down<<"]\n";
  std::cout<<"HIST0 ";arr(h0);std::cout<<"\nHIST1 ";arr(h1);std::cout<<"\n";
 }
}
int main(){historical();pilot();std::cout<<"AK-B-008 VERIFIED\n";}
