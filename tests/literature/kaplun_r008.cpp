#include "raspas_public.hpp"
#include "raspas_rollout.hpp"
#include <iostream>
#include <sstream>
#include <set>
#include <map>
#include <tuple>
using namespace pref;
namespace rr=raspas_public;namespace ref=raspas_rollout;namespace c=competitive;
using Totals=std::array<int,3>;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){check(s.size()==2,"card length");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string x;in>>x;)v.push_back(card(x));return v;}
Mask hand(const char* s){Mask h=0;for(int x:seq(s)){check(!(h&bit(x)),"duplicate");h|=bit(x);}return h;}
Totals finish(c::Raspas r){while(r.played<30)c::play_raspas(r,c::raspas_bot(r));return r.tricks;}
Totals greedy(c::Raspas r,int x){c::play_raspas(r,x);return finish(r);}
using Key=std::tuple<std::array<Mask,3>,int,std::vector<int>>;
struct Self {
 bool reverse;std::map<Key,Totals> memo;
 // Additional tricks only: past totals are additive constants for each actor.
 Totals solve(c::Raspas r){
  if(r.played==30)return {};
  Key k{r.p.hand,r.p.leader,r.p.table};if(auto i=memo.find(k);i!=memo.end())return i->second;
  int a=r.p.next(),best=11;Totals t{};Mask m=c::legal_raspas(r);
  while(m){int x=reverse?31-std::countl_zero(m):std::countr_zero(m);m^=bit(x);auto q=r;c::play_raspas(q,x);auto z=solve(q);for(int i=0;i<3;++i)z[i]+=q.tricks[i]-r.tricks[i];if(z[a]<best){best=z[a];t=z;}}
  return memo.emplace(k,t).first->second;
 }
 int value(c::Raspas r,int x){c::play_raspas(r,x);return r.tricks[2]+solve(r)[2];}
};
void examine(const TableDeal& d,const std::vector<int>& hist,unsigned support,bool after){
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==2,"actor");
 rr::Sampler sampler(v);check(sampler.count()==support,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==v.remaining[0]&&std::popcount(b)==v.remaining[1]&&!(a&v.voids[0])&&!(b&v.voids[1]))brute.insert({a,b,v.own});if(!a)break;}
 auto exact=rr::choose(v,8,1,1);check(exact.exact&&exact.worlds==support&&exact.support==support,"exact metadata");
 unsigned truth=0;std::array<unsigned,32> sums{};std::set<int> extras;
 for(unsigned i=0;i<support;++i){
  auto w=sampler.at(i);actual.insert(w.p.hand);truth+=w.p.hand==r.p.hand;
  auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,8,7,1)==exact,"hidden-world invariance");
  Mask extra=w.p.hand[1]&~hand("CA CK CQ CJ CT");check(std::has_single_bit(extra),"single unknown side card");
  int e=std::countr_zero(extra);extras.insert(e);
  std::cout<<"position="<<hist.size()<<" extra="<<e;
  Self asc{false,{}},desc{true,{}};
  for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);auto g=greedy(w,x);sums[x]+=g[2];std::cout<<" card="<<x<<" greedy="<<g[2]<<" self_asc="<<asc.value(w,x)<<" self_desc="<<desc.value(w,x);}
  std::cout<<"\n";
  if(after){
   // Diagnostic witness: conditional on this hypothetical world, not a fair
   // policy choice or a claim that the real 10S is known after taking AS.
   auto q=w;for(int x:seq("DA DQ DJ S7")){check(q.p.next()==2,"cash line leader");c::play_raspas(q,x);for(int k=0;k<2;++k)c::play_raspas(q,c::raspas_bot(q));}
   std::cout<<"extra="<<e<<" cash_then_exit_greedy="<<finish(q)[2]<<" low_spade_greedy="<<greedy(w,card("S7"))[2]<<"\n";
  }
 }
 check(actual==brute&&actual.size()==support&&truth==1&&extras==std::set<int>{card("ST"),card("DT"),card("D9"),card("D8"),card("D7")},"brute support");
 std::map<int,unsigned> expected=after?std::map<int,unsigned>{{card("SJ"),40},{card("S8"),30},{card("S7"),30},{card("DA"),31},{card("DQ"),31},{card("DJ"),31}}:std::map<int,unsigned>{{card("SA"),30},{card("SJ"),26},{card("S8"),26},{card("S7"),26}};
 check(expected.size()==std::popcount(rr::legal(v)),"candidate count");for(auto [x,sum]:expected)check(sums[x]==sum&&exact.sums[x]==sum,"independent Python sum");
 std::cout<<"position="<<hist.size()<<" support="<<support<<" baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 for(auto [x,sum]:expected)std::cout<<"card="<<x<<" sum="<<sum<<" actual_greedy="<<greedy(r,x)[2]<<"\n";
 std::mt19937_64 rng(2026120208+hist.size());std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u}){
  std::array<unsigned,32> counts{};
  for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}
  std::cout<<"budget="<<budget<<" choices=";for(auto [x,sum]:expected)std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
 }
}
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("SK SQ D7 D8 D9 DT H9 HT HJ HQ"),hand("S9 ST C9 CT CJ CQ CK CA DK H7"),hand("S7 S8 SJ SA DJ DQ DA H8 HA C7")};
 d.talon=hand("C8 HK");d.own_order=seq("SK SQ D7 D8 D9 DT H9 HT HJ HQ C8 HK");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");
 // Kaplun pp205-206: first/second/third columns. Explicit legal witnesses
 // extend the abbreviated concession; never represent them as verbatim history.
 auto hist=seq("SK C9 C7 HT H7 HA H9 DK H8 SQ S9");rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,hist,v);
 check(v.actor()==2&&v.tricks==Totals{1,1,1}&&rr::legal(v)==hand("SA SJ S8 S7"),"critical");
 auto bad=r;for(int x:seq("SJ D9 ST DJ S7 HQ CA S8 HJ CK DQ DT CQ SA D8 CJ DA D7 CT"))c::play_raspas(bad,x);
 check(bad.played==30&&bad.tricks==Totals{2,1,7},"historical totals");
 auto good=r;for(int x:seq("SA S7 HQ ST CT DA HJ CJ DQ DT CQ SJ D9 CK DJ D8 CA S8 D7"))c::play_raspas(good,x);
 check(good.played==30&&good.tricks==Totals{1,7,2},"alternative totals");
 std::cout<<"historical=2/1/7 alternative_witness=1/7/2\n";
 examine(d,hist,5,false);hist.push_back(card("SA"));examine(d,hist,5,true);
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
