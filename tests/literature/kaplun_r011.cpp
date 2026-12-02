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
void run(bool alternate){
 TableDeal d;d.leader=0;
 d.hands={hand(alternate?"S7 S8 SQ C8 CT D9 DA H7 HT HA":"S7 S8 SJ C8 CT D9 DA H7 HT HA"),hand("SA ST C7 CJ CA D8 DT DJ DK H9"),hand("SK S9 C9 CQ CK D7 DQ HJ HQ HK")};
 d.talon=hand(alternate?"SJ H8":"SQ H8");
 d.own_order=seq(alternate?"S7 S8 SQ C8 CT D9 DA H7 HT HA SJ H8":"S7 S8 SJ C8 CT D9 DA H7 HT HA SQ H8");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deck duplicate");all|=h;}check(all==~Mask(0),"deck coverage");
 // Kaplun p211: columns second/third/first. Two possible readings
 // of the blurred first-hand and talon spade honours. No claim of source certainty.
 auto hist=seq("S7 SA SK H7 H9 HJ D9 D8 D7 DA DK DQ CT");rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==1&&v.tricks==Totals{2,1,1}&&rr::legal(v)==hand("CA CJ C7"),"critical");
 auto bad=r;for(int x:seq("C7 C9 C8 CJ CK S9 S8 ST"))c::play_raspas(bad,x);
 check(finish(bad)==Totals{3,5,2},"historical totals");
 auto planned=r;for(int x:seq(alternate?"CA CK ST S9 S8 CJ C9 C8 C7 CQ HA HQ HT DJ HK SQ DT":"CA CK ST S9 S8 CJ C9 C8 C7 CQ HA HQ HT DJ HK SJ DT"))c::play_raspas(planned,x);
 check(planned.played==30&&planned.tricks==Totals{2,4,4},"Kaplun plan witness");
 check(v.voids[0]==0&&v.voids[2]==0,"no opposing hard void");
 rr::Sampler sampler(v);check(sampler.count()==462,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==5&&std::popcount(b)==6)brute.insert({a,v.own,b});if(!a)break;}
 auto exact=rr::choose(v,462,1,1);auto sampled=rr::choose(v,8,7,1);
 check(exact.exact&&exact.worlds==462&&exact.support==462&&exact.card==card("C7"),"exact metadata and choice");
 unsigned truth=0;std::array<unsigned,32> sums{};std::map<int,std::map<int,unsigned>> histograms;std::map<int,unsigned> delta;
 for(unsigned i=0;i<462;++i){auto w=sampler.at(i);actual.insert(w.p.hand);truth+=w.p.hand==r.p.hand;auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,8,7,1)==sampled,"public view and decision invariance");
 for(int x:seq("CA CJ C7")){int g=greedy(w,x)[1];sums[x]+=g;++histograms[x][g];}
 ++delta[greedy(w,card("CA"))[1]-greedy(w,card("C7"))[1]];
 }
 check(actual==brute&&actual.size()==462&&truth==1,"independent support");
 std::map<int,unsigned> expected{{card("CA"),alternate?2167u:2195u},{card("CJ"),2119},{card("C7"),alternate?1881u:1929u}};
 std::cout<<"alternate="<<alternate<<" support=462 baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 Self asc{false,{}},desc{true,{}};
 for(auto [x,sum]:expected){check(sums[x]==sum&&exact.sums[x]==sum,"independent Python sum");auto q=r;c::play_raspas(q,x);auto a=asc.solve(q),b=desc.solve(q);check(a[1]==b[1]&&a[1]==(x==card("CA")?3:x==card("CJ")?4:6),"actual self-interested values");
 std::cout<<"card="<<x<<" sum="<<sum<<" actual_greedy="<<greedy(r,x)[1]<<" self_asc="<<a[1]<<" self_desc="<<b[1]<<" histogram=";for(auto [k,n]:histograms[x])std::cout<<k<<":"<<n<<",";std::cout<<"\n";}
 std::cout<<"paired_CA_minus_C7=";for(auto [k,n]:delta)std::cout<<k<<":"<<n<<",";std::cout<<"\n";
 std::mt19937_64 rng(2026120211);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u,462u}){std::array<unsigned,32> counts{};for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}std::cout<<"budget="<<budget<<" choices=";for(auto [x,sum]:expected)std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";}
}
int main(){try{run(false);run(true);return 0;}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
