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
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("S8 C7 CJ CA D7 D9 DK H8 HQ HK"),hand("ST SJ SK C8 CQ DA DT H7 HT HA"),hand("S7 S9 SQ C9 CT CK D8 DQ H9 HJ")};
 d.talon=hand("DJ SA");d.own_order=seq("S8 C7 CJ CA D7 D9 DK H8 HQ HK DJ SA");
 Mask all=d.talon;check(std::popcount(all)==2,"talon");for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deck duplicate");all|=h;}check(all==~Mask(0),"deck coverage");
 // Kaplun pp214-215, fixed columns second/third/first. The concession
 // after trick 8 is completed by a legal witness, not a quoted transcript.
 auto hist=seq("D9 DT D8 S8 ST S9 H8 HA HJ DA DQ DK HT H9 HK CJ CQ CT C8 C9 CA");rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==0&&v.tricks==Totals{2,5,0}&&rr::legal(v)==hand("HQ D7 C7"),"critical");
 auto bad=r;for(int x:seq("HQ H7 CK"))c::play_raspas(bad,x);check(finish(bad)==Totals{5,5,0},"source totals");
 check(greedy(r,card("C7"))==Totals{2,7,1},"alternative greedy");
 check(v.voids[1]==0&&v.voids[2]==0,"no opposing hard voids");
 rr::Sampler sampler(v);check(sampler.count()==20,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==3&&std::popcount(b)==3)brute.insert({v.own,a,b});if(!a)break;}
 auto exact=rr::choose(v,20,1,1);auto sampled=rr::choose(v,8,7,1);
 check(exact.exact&&exact.worlds==20&&exact.support==20&&exact.card==card("C7"),"exact metadata and choice");
 unsigned truth=0;std::array<unsigned,32> sums{};
 std::map<int,std::array<unsigned,3>> totals;
 std::map<int,std::array<std::map<int,unsigned>,3>> histogram,paired;
 std::map<int,std::map<int,std::array<unsigned,4>>> groups;
 for(unsigned i=0;i<20;++i){
  auto w=sampler.at(i);actual.insert(w.p.hand);bool real=w.p.hand==r.p.hand;truth+=real;auto alt=rr::public_view(w,v.seen,v.voids);
  check(alt==v&&rr::choose(alt,20,7,1)==exact&&rr::choose(alt,8,7,1)==sampled,"public view and decision invariance");
  int group=((w.p.hand[2]&bit(card("H7")))?2:0)+((w.p.hand[2]&bit(card("CK")))?1:0);
  Self asc{false,{}},desc{true,{}};std::map<int,std::array<int,3>> values;
  for(int x:seq("HQ D7 C7")){auto q=w;c::play_raspas(q,x);auto g=greedy(w,x),a=asc.solve(q),b=desc.solve(q);
   auto z=std::array<int,3>{g[0],a[0],b[0]};values[x]=z;sums[x]+=z[0];auto& row=groups[group][x];++row[0];
   for(int j=0;j<3;++j){totals[x][j]+=z[j];++histogram[x][j][z[j]];row[j+1]+=z[j];}
   if(real)std::cout<<"actual_card="<<x<<" greedy="<<z[0]<<" self_asc="<<z[1]<<" self_desc="<<z[2]<<" full_self_asc="<<a[0]<<"/"<<a[1]<<"/"<<a[2]<<"\n";
  }
  for(int x:seq("D7 C7"))for(int j=0;j<3;++j)++paired[x][j][values[x][j]-values[card("HQ")][j]];
 }
 check(actual==brute&&actual.size()==20&&truth==1,"independent support");
 std::map<int,std::array<unsigned,3>> expected{{card("HQ"),{98,84,84}},{card("D7"),{86,100,100}},{card("C7"),{52,52,56}}};
 for(auto [x,z]:expected){check(totals[x]==z&&exact.sums[x]==z[0],"independent Python sum");
  std::cout<<"card="<<x<<" greedy_sum="<<z[0]<<" self_asc_sum="<<z[1]<<" self_desc_sum="<<z[2];
  for(int j=0;j<3;++j){std::cout<<" hist"<<j<<"=";for(auto [k,n]:histogram[x][j])std::cout<<k<<":"<<n<<",";}std::cout<<"\n";
 }
 for(auto [g,m]:groups)for(auto [x,z]:m)std::cout<<"group="<<g<<" card="<<x<<" worlds="<<z[0]<<" greedy_sum="<<z[1]<<" self_asc_sum="<<z[2]<<" self_desc_sum="<<z[3]<<"\n";
 for(auto [x,models]:paired)for(int j=0;j<3;++j){std::cout<<"paired_minus_HQ="<<x<<" model="<<j<<" histogram=";for(auto [k,n]:models[j])std::cout<<k<<":"<<n<<",";std::cout<<"\n";}
 check(groups[3][card("HQ")]==std::array<unsigned,4>{4,19,12,12},"author conditional cohort");
 std::cout<<"historical=5/5/0 alternative_greedy=2/7/1 support=20 baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 std::mt19937_64 rng(2026120213);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u}){std::array<unsigned,32> counts{};for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}if(budget>=20)check(counts[card("C7")]==128,"exact seed invariance");std::cout<<"budget="<<budget<<" choices=";for(auto [x,z]:expected)std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";}
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
