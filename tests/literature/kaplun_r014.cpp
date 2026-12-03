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
using Key=std::tuple<std::array<Mask,3>,int,std::vector<int>,Totals>;
struct Self{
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
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==0,"actor");
 rr::Sampler sampler(v);check(sampler.count()==support,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==v.remaining[1]&&std::popcount(b)==v.remaining[2]&&!(a&v.voids[1])&&!(b&v.voids[2]))brute.insert({v.own,a,b});if(!a)break;}
 auto sampled=rr::choose(v,8,7,1);
 unsigned truth=0;std::array<unsigned,32> sums{},ascsum{},descsum{};std::map<int,unsigned> delta,adelta,ddelta;
 int preferred=hist.size()==6?card("SQ"):card("CJ"),historical=hist.size()==6?card("DA"):card("C8");
 for(unsigned i=0;i<support;++i){auto w=sampler.at(i);actual.insert(w.p.hand);truth+=w.p.hand==r.p.hand;auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v,"public view invariance");
 if(support<=6||i==0||i==support/2||i+1==support)check(rr::choose(alt,8,7,1)==sampled,"decision invariance");
 Self asc{false,{}},desc{true,{}};std::array<int,32> g{},a{},b{};
 for(auto [x,sum]:expected){g[x]=greedy(w,x)[0];sums[x]+=g[x];if(support<=6){auto q=w;c::play_raspas(q,x);a[x]=asc.solve(q)[0];b[x]=desc.solve(q)[0];ascsum[x]+=a[x];descsum[x]+=b[x];}}
 ++delta[g[preferred]-g[historical]];if(support<=6){++adelta[a[preferred]-a[historical]];++ddelta[b[preferred]-b[historical]];}
 }
 check(actual==brute&&actual.size()==support&&truth==1,"independent support");
 int best=c::raspas_bot(r);for(auto [x,sum]:expected){check(sums[x]==sum,"independent Python sum");if(sums[x]<sums[best])best=x;
 std::cout<<"position="<<hist.size()<<" card="<<x<<" greedy_sum="<<sum<<" self_asc_sum="<<ascsum[x]<<" self_desc_sum="<<descsum[x]<<" actual_greedy="<<greedy(r,x)[0]<<"\n";}
 if(support<=6){auto exact=rr::choose(v,8,7,1);check(exact.exact&&exact.worlds==support&&exact.sums==sums&&exact.card==best,"native exact result");
 std::map<int,std::array<unsigned,2>> ex{{card("HQ"),{30,33}},{card("HJ"),{30,33}},{card("H7"),{39,32}},{card("CJ"),{28,28}},{card("C8"),{36,36}}};
 for(auto [x,z]:ex)check(ascsum[x]==z[0]&&descsum[x]==z[1],"independent self-interested sums");
 check(adelta==std::map<int,unsigned>{{-2,2},{-1,4}}&&ddelta==adelta,"paired diagnostic improvement");
 }
 std::cout<<"position="<<hist.size()<<" support="<<support<<" baseline="<<c::raspas_bot(r)<<" exhaustive_choice="<<best<<" paired=";for(auto [x,n]:delta)std::cout<<x<<":"<<n<<",";std::cout<<"\n";
 std::mt19937_64 rng(2026120214+hist.size());
 for(unsigned budget:{8u,32u,128u}){std::array<unsigned,32> counts{};for(int i=0;i<128;++i){auto seed=rng();auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}std::cout<<"position="<<hist.size()<<" budget="<<budget<<" choices=";for(auto [x,z]:expected)std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";}
}
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("S9 SQ C8 CJ DJ DA H7 HJ HQ H9"),hand("SA ST C7 C9 CQ D7 D8 D9 DT DK"),hand("S7 SJ SK CT CK CA DQ H8 HT HK")};
 d.talon=hand("HA S8");d.own_order=seq("S9 SQ C8 CJ DJ DA H7 HJ HQ H9 HA S8");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deck duplicate");all|=h;}check(all==~Mask(0),"deck coverage");
 // Kaplun p216. Final three unrecorded cards are a legal witness.
 auto hist=seq("H9 SA H8 S9 ST S7 DA DK DQ DJ DT CA SQ CQ SJ C8 C7 CK CT CJ C9 HJ D7 HT H7 D8 HK SK HQ D9");
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(r.played==30&&r.tricks==Totals{6,1,3},"historical totals");
 auto h3=std::vector<int>(hist.begin(),hist.begin()+6),h6=std::vector<int>(hist.begin(),hist.begin()+15);
 auto a=rr::replay(d,c::Convention::Sochi,h3,v);for(int x:seq("SQ DK SJ DJ DT DQ HT H7 CQ CT C8 C9 SK DA D9 HK HQ D8 CK CJ C7 CA HJ D7"))c::play_raspas(a,x);check(a.tricks==Totals{2,1,7}&&a.played==30,"early plan witness");
 a=rr::replay(d,c::Convention::Sochi,h6,v);for(int x:seq("CJ C9 CT C8 C7 CK HT H7 D9 SK HQ D8 HK HJ D7"))c::play_raspas(a,x);check(a.tricks==Totals{5,1,4}&&a.played==30,"late plan witness");
 std::cout<<"historical=6/1/3 early_plan=2/1/7 late_plan=5/1/4\n";
 examine(d,h3,3003,{{card("SQ"),11550},{card("HQ"),18266},{card("HJ"),15719},{card("H7"),11310},{card("DA"),10432},{card("DJ"),10524},{card("CJ"),14014},{card("C8"),10742}});
 examine(d,h6,6,{{card("HQ"),35},{card("HJ"),35},{card("H7"),25},{card("CJ"),32},{card("C8"),25}});
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
