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
 d.hands={hand("SQ SJ S8 HA HJ DQ DT CJ C8 C7"),hand("SA ST S7 DA DK D9 D8 D7 CA CK"),hand("SK S9 HK HQ HT H9 H8 H7 CT C9")};
 d.talon=hand("DJ CQ");d.own_order=seq("SQ SJ S8 HA HJ DQ DT CJ C8 C7 DJ CQ");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deck duplicate");all|=h;}check(all==~Mask(0),"deck coverage");
 // Kaplun pp217-218: fixed columns first/second/third. The final concession
 // is completed by greedy legal play, not a purported historical transcript.
 auto hist=seq("DT D8 SK C8 CK CT HJ CA HT HA SA HQ");rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==0&&v.tricks==Totals{3,1,0},"critical");
 auto historical=r;for(int x:seq("C7 ST C9 S9 S8 S7"))c::play_raspas(historical,x);
 check(finish(historical)==Totals{3,1,6},"source totals");
 // Witnesses of the alternative described on p218. Third hand takes HJ
 // with HQ, then leads either black nine. Other responses use the unchanged bot.
 auto earlier=rr::replay(d,c::Convention::Sochi,seq("DT D8 SK C8 CK CT HJ CA HQ"),v);
 for(auto [lead,catcher,exit]:std::vector<std::tuple<int,int,int>>{{card("S9"),card("SQ"),card("C7")},{card("C9"),card("CJ"),card("S8")}}){
  auto q=earlier;c::play_raspas(q,lead);c::play_raspas(q,catcher);c::play_raspas(q,c::raspas_bot(q));
  check(q.p.next()==0,"first hand takes black lead");c::play_raspas(q,card("HA"));for(int i=0;i<2;++i)c::play_raspas(q,c::raspas_bot(q));
  check(q.p.next()==0,"heart cash");c::play_raspas(q,exit);check(finish(q)==Totals{3,1,6},"alternative witness");
 }
 r=rr::replay(d,c::Convention::Sochi,hist,v);
 rr::Sampler sampler(v);check(sampler.count()==6,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==6&&std::popcount(b)==6&&!(a&v.voids[1])&&!(b&v.voids[2]))brute.insert({v.own,a,b});if(!a)break;}
 auto exact=rr::choose(v,8,7,1);check(exact.exact&&exact.worlds==6&&exact.support==6&&exact.card==card("S8"),"native exact");
 std::map<int,std::array<unsigned,3>> expected{{card("SQ"),{36,26,26}},{card("SJ"),{36,26,26}},{card("S8"),{21,36,36}},{card("DQ"),{26,26,26}},{card("CJ"),{39,29,29}},{card("C7"),{24,31,35}}},sums;
 std::map<int,std::array<std::map<int,unsigned>,3>> paired;
 unsigned truth=0,club=0,refined=0;
 for(unsigned i=0;i<6;++i){
  auto w=sampler.at(i);actual.insert(w.p.hand);bool real=w.p.hand==r.p.hand;truth+=real;
  auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,8,7,1)==exact,"hidden-world invariance");
  bool cl=(w.p.hand[2]&bit(card("C9")))!=0;bool rf=cl&&!(w.p.hand[2]&bit(card("S7")));club+=cl;refined+=rf;
  Self asc{false,{}},desc{true,{}};std::map<int,std::array<int,3>> vals;
  for(auto [x,z]:expected){auto q=w;c::play_raspas(q,x);auto g=greedy(w,x),a=asc.solve(q),b=desc.solve(q);
   auto vv=std::array<int,3>{g[0],a[0],b[0]};vals[x]=vv;for(int j=0;j<3;++j)sums[x][j]+=vv[j];
   std::cout<<"world="<<i<<" actual="<<real<<" C9_on_third="<<cl<<" refined="<<rf<<" card="<<x<<" greedy="<<vv[0]<<" asc="<<vv[1]<<" desc="<<vv[2]<<"\n";
  }
  for(auto [x,z]:vals)for(int j=0;j<3;++j)++paired[x][j][vals[card("C7")][j]-z[j]];
 }
 check(actual==brute&&actual.size()==6&&truth==1&&club==3&&refined==2,"support and cohorts");
 for(auto [x,z]:expected){check(sums[x]==z&&exact.sums[x]==z[0],"independent Python sum");
  std::cout<<"card="<<x<<" greedy_sum="<<z[0]<<" asc_sum="<<z[1]<<" desc_sum="<<z[2];
  for(int j=0;j<3;++j){std::cout<<" paired_C7_minus_model"<<j<<"=";for(auto [k,n]:paired[x][j])std::cout<<k<<":"<<n<<",";}std::cout<<"\n";
 }
 std::cout<<"historical=3/1/6 support=6 baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 std::mt19937_64 rng(2026120215);
 for(unsigned budget:{8u,32u,128u})for(int i=0;i<128;++i){auto seed=rng();auto a=rr::choose(v,budget,seed,1);auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a==exact&&a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference and exact seed invariance");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}
 std::cout<<"384 exact decisions and worker comparisons passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
