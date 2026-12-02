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
TableDeal make(const char* a,const char* b,const char* c,const char* talon){
 TableDeal d;d.leader=0;d.hands={hand(a),hand(b),hand(c)};d.talon=hand(talon);d.own_order=seq(a);auto t=seq(talon);d.own_order.insert(d.own_order.end(),t.begin(),t.end());
 Mask all=d.talon;check(std::popcount(all)==2,"talon");for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");return d;
}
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
void examine(const TableDeal& d,const std::vector<int>& history,unsigned n,unsigned support,int actor,const std::map<int,unsigned>& expected,int preferred,Mask selfmoves){
 std::vector<int> hist(history.begin(),history.begin()+n);
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==actor,"actor");
 rr::Sampler sampler(v);check(sampler.count()==support,"support");
 int a=(actor+1)%3,b=(actor+2)%3;Mask unseen=~(v.own|v.seen|d.talon);
 std::set<std::array<Mask,3>> brute,actual;
 for(Mask h=unseen;;h=(h-1)&unseen){Mask k=unseen^h;if(std::popcount(h)==v.remaining[a]&&std::popcount(k)==v.remaining[b]&&!(h&v.voids[a])&&!(k&v.voids[b])){std::array<Mask,3> hands{};hands[actor]=v.own;hands[a]=h;hands[b]=k;brute.insert(hands);}if(!h)break;}
 unsigned truth=0;std::array<unsigned,32> sums{};std::map<int,std::vector<int>> results;
 for(unsigned i=0;i<support;++i){
  auto w=sampler.at(i);actual.insert(w.p.hand);truth+=w.p.hand==r.p.hand;
  auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v,"hidden-world public view invariance");
  if(support<=56||i==0||i==support/2||i+1==support)check(rr::choose(alt,8,7,1)==rr::choose(v,8,7,1),"hidden-world decision invariance");
  for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);int z=greedy(w,x)[actor];sums[x]+=z;results[x].push_back(z);}
 }
 check(brute==actual&&actual.size()==support&&truth==1,"brute support");
 int best=c::raspas_bot(r);for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);if(sums[x]<sums[best])best=x;}
 check(expected.size()==results.size(),"candidate count");
 for(auto [x,sum]:expected)check(sums[x]==sum,"independent expected rollout sum");
 if(support<=512){auto exact=rr::choose(v,support,1,1);check(exact.exact&&exact.worlds==support&&exact.sums==sums&&exact.card==best,"native exact result");}
 std::cout<<"position="<<n<<" actor="<<actor<<" support="<<support<<" baseline="<<c::raspas_bot(r)<<" exhaustive_choice="<<best<<" preferred="<<preferred<<" native_exact="<<(support<=512)<<"\n";
 Self asc{false,{}},desc{true,{}};
 for(auto [x,z]:results){
  std::map<int,unsigned> histo;for(int k:z)++histo[k];
  std::cout<<"card="<<x<<" sum="<<sums[x]<<" actual_greedy="<<greedy(r,x)[actor];
  if(selfmoves&bit(x)){auto q=r;c::play_raspas(q,x);auto p=asc.solve(q),t=desc.solve(q);std::cout<<" self_asc="<<p[actor]<<" self_desc="<<t[actor];}
  std::cout<<" histogram=";for(auto [k,count]:histo)std::cout<<k<<":"<<count<<",";std::cout<<"\n";
 }
 if(preferred>=0){std::map<int,unsigned> delta;for(unsigned i=0;i<support;++i)++delta[results[preferred][i]-results[best][i]];std::cout<<"paired_preferred_minus_best=";for(auto [k,count]:delta)std::cout<<k<<":"<<count<<",";std::cout<<"\n";}
 if(n==9){std::map<int,std::array<unsigned,3>> splits;for(unsigned i=0;i<support;++i){auto w=sampler.at(i);auto& z=splits[std::popcount(w.p.hand[1]&Mask(255))];++z[0];z[1]+=results[card("DT")][i];z[2]+=results[card("SQ")][i];}for(auto [k,z]:splits)std::cout<<"spades_on_second="<<k<<" count="<<z[0]<<" DT_sum="<<z[1]<<" SQ_sum="<<z[2]<<"\n";}
 std::mt19937_64 rng(2026120206+n+actor);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u}){
  std::array<unsigned,32> counts{};
  for(auto seed:seeds){auto p=rr::choose(v,budget,seed,1);++counts[p.card];auto q=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(p.card==q.card&&p.worlds==q.worlds&&p.exact==q.exact&&p.sums==q.sum,"serial reference");check(p==rr::choose(v,budget,seed,2)&&p==rr::choose(v,budget,seed,4),"worker equality");}
  std::cout<<"budget="<<budget<<" choices=";for(auto [x,z]:results)std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
 }
}
int main(){try{
 auto d6=make("S7 ST SQ SK CA CQ C9 DQ DT D8","S9 CK CJ CT D7 D9 DJ HT HJ HK","SA SJ C7 C8 DK DA H7 H8 H9 HQ","S8 HA");
 // Page 203: fixed-seat columns first/second/third. Last two tricks are
 // legal witnesses for the abbreviated concession, not a quoted transcript.
 auto h6=seq("ST S9 SA CA HJ H9 CQ CJ C8 C9 CT C7 HT H8 DQ D9 DK DT SJ S7 HK DA D8 DJ HQ SK CK H7 SQ D7");
 rr::View v;auto r=rr::replay(d6,c::Convention::Sochi,h6,v);check(r.played==30&&r.tricks==Totals{1,3,6},"source 6 totals");
 std::cout<<"AK-R-006 historical=1/3/6\n";
 examine(d6,h6,15,56,1,{{card("HK"),236},{card("DJ"),231},{card("D9"),197},{card("D7"),217},{card("CK"),268}},card("HK"),hand("HK DJ D9 D7 CK"));
 examine(d6,h6,18,35,2,{{card("SJ"),118},{card("HQ"),157},{card("H7"),133},{card("DA"),118}},card("DA"),hand("SJ HQ H7 DA"));
 examine(d6,h6,21,4,2,{{card("HQ"),24},{card("H7"),24},{card("DA"),24}},-1,hand("HQ H7 DA"));
 auto d7=make("SK SQ SJ C8 CK CQ CJ DT H7 H8","ST S7 C9 DK D7 DJ HT H9 HA HK","S8 SA C7 CT D9 DA D8 DQ HJ HQ","CA S9");
 // Page 204: fixed-seat columns third/first/second. Last two tricks
 // constructed to verify published concession totals.
 auto h7=seq("C8 C9 C7 SK ST S8 CK DK CT SQ S7 SA HJ H8 HT HQ H7 H9 D9 DT D7 SJ DJ DA CJ HA D8 CQ HK DQ");
 r=rr::replay(d7,c::Convention::Sochi,h7,v);check(r.played==30&&r.tricks==Totals{6,1,3},"source 7 totals");
 std::cout<<"AK-R-007 historical_first_second_third=6/1/3\n";
 examine(d7,h7,9,3432,0,{{card("SQ"),11230},{card("SJ"),11230},{card("H8"),14483},{card("H7"),14483},{card("DT"),11326},{card("CQ"),20308},{card("CJ"),20332}},card("DT"),hand("SQ SJ DT"));
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
