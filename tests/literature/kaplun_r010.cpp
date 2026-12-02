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
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(s.size()==2&&a<4&&b<8,"card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string x;in>>x;)v.push_back(card(x));return v;}
Mask hand(const char* s){Mask h=0;for(int x:seq(s)){check(!(h&bit(x)),"duplicate");h|=bit(x);}return h;}
Totals greedy(c::Raspas r,int x){c::play_raspas(r,x);while(r.played<30)c::play_raspas(r,c::raspas_bot(r));return r.tricks;}
using Key=std::tuple<std::array<Mask,3>,int,std::vector<int>,Totals>;
struct Self {
 bool reverse;std::map<Key,Totals> memo;
 Totals solve(c::Raspas r){
  if(r.played==30)return r.tricks;
  Key k{r.p.hand,r.p.leader,r.p.table,r.tricks};if(auto i=memo.find(k);i!=memo.end())return i->second;
  int a=r.p.next(),best=11;Totals t{};Mask m=c::legal_raspas(r);
  while(m){int x=reverse?31-std::countl_zero(m):std::countr_zero(m);m^=bit(x);auto q=r;c::play_raspas(q,x);auto z=solve(q);if(z[a]<best){best=z[a];t=z;}}
  return memo.emplace(k,t).first->second;
 }
};
void examine(const TableDeal& d,const std::vector<int>& hist,unsigned support,const std::map<int,unsigned>& expected){
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==1,"actor");
 rr::Sampler sampler(v);check(sampler.count()==support,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==v.remaining[0]&&std::popcount(b)==v.remaining[2]&&!(a&v.voids[0])&&!(b&v.voids[2]))brute.insert({a,v.own,b});if(!a)break;}
 auto exact=rr::choose(v,support,1,1);check(exact.exact&&exact.worlds==support&&exact.support==support,"exact metadata");
 std::array<unsigned,32> sums{},ascsum{},descsum{};unsigned truth=0,behaviour=0;Mask forced3=~Mask(0);
 for(unsigned i=0;i<support;++i){
  auto w=sampler.at(i);actual.insert(w.p.hand);truth+=w.p.hand==r.p.hand;forced3&=w.p.hand[2];
  auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,8,7,1)==rr::choose(v,8,7,1),"hidden-world invariance");
  if((w.p.hand[2]&hand("CQ CJ"))==hand("CQ CJ"))++behaviour;
  Self asc{false,{}},desc{true,{}};
  for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);sums[x]+=greedy(w,x)[1];if(hist.size()==18){auto q=w;c::play_raspas(q,x);ascsum[x]+=asc.solve(q)[1];descsum[x]+=desc.solve(q)[1];}}
 }
 check(actual==brute&&actual.size()==support&&truth==1,"brute support");
 if(hist.size()==18)check(behaviour==1&&forced3==hand("DA DQ"),"conditional unique world");
 std::cout<<"position="<<hist.size()<<" support="<<support<<" forced3="<<forced3<<" conditional_both_clubs="<<behaviour<<" baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 Self asc{false,{}},desc{true,{}};
 auto print=[](Totals z){std::cout<<z[0]<<"/"<<z[1]<<"/"<<z[2];};
 for(auto [x,sum]:expected){
  check(sums[x]==sum&&exact.sums[x]==sum,"independent Python sum");
  auto q=r;c::play_raspas(q,x);
  std::cout<<"card="<<x<<" sum="<<sum<<" self_asc_sum="<<ascsum[x]<<" self_desc_sum="<<descsum[x]<<" actual_greedy=";print(greedy(r,x));std::cout<<" actual_self_asc=";print(asc.solve(q));std::cout<<" actual_self_desc=";print(desc.solve(q));std::cout<<"\n";
 }
 std::mt19937_64 rng(2026120210+hist.size());std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u}){
  std::array<unsigned,32> counts{};
  for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}
  std::cout<<"budget="<<budget<<" choices=";for(auto [x,sum]:expected)std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
 }
}
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("S8 ST SJ SK CA CT H7 HT HK HA"),hand("S7 S9 SQ C8 C9 CK D9 DJ DK HJ"),hand("SA C7 CJ CQ D7 D8 DQ DA H9 HQ")};
 d.talon=hand("DT H8");d.own_order=seq("S8 ST SJ SK CA CT H7 HT HK HA DT H8");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");
 // Kaplun pp209-210, columns second/third/first; chronological plays.
 auto hist=seq("CA D9 D8 HT HJ H9 CT C9 C7 H7 DK HQ SA SK SQ D7 HA DJ");rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==1&&v.tricks==Totals{1,3,2},"critical");
 auto spades=r,clubs=r;
 // Reconstructed legal witnesses of abbreviated play, not verbatim ending.
 for(int x:seq("S9 DA S8 S7 DQ SJ ST CK CQ HK C8 CJ"))c::play_raspas(spades,x);
 for(int x:seq("CK CJ HK C8 CQ SJ DA ST S9 DQ S8 S7"))c::play_raspas(clubs,x);
 check(spades.played==30&&spades.tricks==Totals{4,4,2},"source totals");
 check(clubs.played==30&&clubs.tricks==Totals{1,4,5},"alternative transfer");
 auto early=rr::replay(d,c::Convention::Sochi,std::vector<int>(hist.begin(),hist.begin()+10),v);
 for(int x:seq("SQ HQ SA SK S9 DQ SJ DK S7 DA ST S8 DJ D7 HA CK CQ HK C8 CJ"))c::play_raspas(early,x);
 check(early.played==30&&early.tricks==Totals{5,3,2},"earlier spade discard witness");
 std::cout<<"historical=4/4/2 alternative_clubs=1/4/5 earlier_spade_discard=5/3/2\n";
 examine(d,std::vector<int>(hist.begin(),hist.begin()+10),210,{{card("SQ"),886},{card("S9"),963},{card("S7"),988},{card("DK"),664},{card("DJ"),668},{card("CK"),824},{card("C8"),1067}});
 examine(d,hist,15,{{card("S9"),51},{card("S7"),50},{card("CK"),60},{card("C8"),48}});
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
