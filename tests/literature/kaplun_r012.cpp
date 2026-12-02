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
 d.hands={hand("SK SQ SJ ST S7 C8 C9 HA H7 DJ"),hand("SA S9 S8 HK HQ HJ H8 CQ CT DT"),hand("CA CK CJ C7 DA DQ D8 D7 HT H9")};
 d.talon=hand("DK D9");d.own_order=seq("SK SQ SJ ST S7 C8 C9 HA H7 DJ DK D9");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deck duplicate");all|=h;}check(all==~Mask(0),"deck coverage");
 // Kaplun pp212-213. Fixed columns second/third/first. Page 212 gives
 // 5/2/3, page 213 gives 6/1/3; the latter is incompatible with replay
 // under the implemented Sochi-style opening (third already has 2).
 auto hist=seq("DJ DT D8 HA CQ DA C9 CT CK HT H7 HQ");rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==1&&v.tricks==Totals{1,1,2},"critical");
 auto bad=r,good=r;
 // Trick 7 and concession are completed by legal witnesses.
 for(int x:seq("S9 H9 ST SJ S8 CA SK SA DQ HK D7 SQ HJ CJ S7 H8 C7 C8"))c::play_raspas(bad,x);
 for(int x:seq("H8 H9 C8 DQ SK SA D7 SQ S9 CA SJ S8 CJ ST HK C7 S7 HJ"))c::play_raspas(good,x);
 check(bad.played==30&&bad.tricks==Totals{3,5,2},"p212 totals");
 check(good.played==30&&good.tricks==Totals{1,1,8},"Kaplun one-trick witness");
 rr::Sampler sampler(v);check(sampler.count()==210,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==6&&std::popcount(b)==6&&!(a&v.voids[0])&&!(b&v.voids[2]))brute.insert({a,v.own,b});if(!a)break;}
 auto exact=rr::choose(v,210,1,1),sampled=rr::choose(v,8,7,1);
 check(exact.exact&&exact.worlds==210&&exact.support==210&&exact.card==card("H8"),"exact metadata and choice");
 unsigned truth=0;std::array<unsigned,32> sums{};std::map<int,std::map<int,unsigned>> histograms;std::map<int,unsigned> delta;
 std::map<int,std::array<unsigned,33>> groups;
 for(unsigned i=0;i<210;++i){
  auto w=sampler.at(i);actual.insert(w.p.hand);truth+=w.p.hand==r.p.hand;auto alt=rr::public_view(w,v.seen,v.voids);
  check(alt==v&&rr::choose(alt,8,7,1)==sampled,"public view and decision invariance");
  int loc=(w.p.hand[0]&bit(card("H9")))?0:2;auto& group=groups[loc];++group[32];
  for(int x:seq("SA S9 S8 HK HJ H8")){int g=greedy(w,x)[1];sums[x]+=g;group[x]+=g;++histograms[x][g];}
  ++delta[greedy(w,card("H8"))[1]-greedy(w,card("S9"))[1]];
 }
 check(actual==brute&&actual.size()==210&&truth==1,"independent support");
 std::map<int,unsigned> expected{{card("SA"),481},{card("S9"),244},{card("S8"),236},{card("HK"),489},{card("HJ"),489},{card("H8"),227}};
 std::map<int,int> selfExpected{{card("SA"),6},{card("S9"),5},{card("S8"),5},{card("HK"),5},{card("HJ"),5},{card("H8"),1}};
 std::cout<<"historical_first_second_third=3/5/2 alternative=1/1/8 support=210 baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 Self asc{false,{}},desc{true,{}};
 for(auto [x,sum]:expected){
  check(sums[x]==sum&&exact.sums[x]==sum,"independent Python sum");auto q=r;c::play_raspas(q,x);auto a=asc.solve(q),b=desc.solve(q);
  check(a[1]==b[1]&&a[1]==selfExpected[x],"actual self-interested values");
  std::cout<<"card="<<x<<" sum="<<sum<<" actual_greedy="<<greedy(r,x)[1]<<" self_asc="<<a[1]<<" self_desc="<<b[1]<<" histogram=";for(auto [k,n]:histograms[x])std::cout<<k<<":"<<n<<",";std::cout<<"\n";
 }
 check(groups[0][32]==126&&groups[2][32]==84,"H9 location counts");
 for(auto [loc,g]:groups){std::cout<<"H9_location="<<loc<<" worlds="<<g[32];for(auto [x,sum]:expected)std::cout<<" card="<<x<<":"<<g[x];std::cout<<"\n";}
 std::cout<<"paired_H8_minus_S9=";for(auto [k,n]:delta)std::cout<<k<<":"<<n<<",";std::cout<<"\n";
 std::mt19937_64 rng(2026120212);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u,210u}){std::array<unsigned,32> counts{};for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}std::cout<<"budget="<<budget<<" choices=";for(auto [x,sum]:expected)std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";}
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
