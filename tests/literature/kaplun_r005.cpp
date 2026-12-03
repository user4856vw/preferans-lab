#include "raspas_public.hpp"
#include "raspas_rollout.hpp"
#include <iostream>
#include <sstream>
#include <set>
#include <map>
using namespace pref;
namespace rr=raspas_public;namespace ref=raspas_rollout;namespace c=competitive;
using Totals=std::array<int,3>;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){check(s.size()==2,"card length");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string x;in>>x;)v.push_back(card(x));return v;}
Mask hand(const char* s){Mask h=0;for(int x:seq(s)){check(!(h&bit(x)),"duplicate");h|=bit(x);}return h;}
Totals greedy(c::Raspas r,int x){c::play_raspas(r,x);while(r.played<30)c::play_raspas(r,c::raspas_bot(r));return r.tricks;}
Totals self(c::Raspas r,bool reverse){
 if(r.played==30)return r.tricks;
 int actor=r.p.next(),best=11;Totals t{};Mask m=c::legal_raspas(r);
 while(m){int x=reverse?31-std::countl_zero(m):std::countr_zero(m);m^=bit(x);auto q=r;c::play_raspas(q,x);auto z=self(q,reverse);if(z[actor]<best){best=z[actor];t=z;}}
 return t;
}
void examine(const TableDeal& d,const std::vector<int>& hist,unsigned support,Mask must3,int expected){
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);check(v.actor()==0,"actor");
 rr::Sampler sampler(v);check(sampler.count()==support,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==v.remaining[1]&&std::popcount(b)==v.remaining[2]&&!(a&v.voids[1])&&!(b&v.voids[2]))brute.insert({v.own,a,b});if(!a)break;}
 auto exact=rr::choose(v,support,1,1);check(exact.exact&&exact.worlds==support&&exact.support==support,"exact metadata");
 check(exact.card==expected,"reference exact decision changed");
 unsigned truth=0;Mask forced3=~Mask(0);std::array<unsigned,32> sums{};
 for(unsigned i=0;i<support;++i){
  auto w=sampler.at(i);actual.insert(w.p.hand);truth+=w.p.hand==r.p.hand;forced3&=w.p.hand[2];
  auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,8,7,1)==rr::choose(v,8,7,1),"hidden-world invariance");
  for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);sums[x]+=greedy(w,x)[0];}
 }
 check(actual==brute&&actual.size()==support&&truth==1&&forced3==must3,"independent allocation and compelled holding");
 std::cout<<"position="<<hist.size()<<" support="<<support<<" forced_third_mask="<<forced3<<" baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);check(sums[x]==exact.sums[x],"rollout sum");std::cout<<"card="<<x<<" sum="<<sums[x]<<" actual_greedy="<<greedy(r,x)[0];
  if(support==1){auto q=r;c::play_raspas(q,x);auto a=self(q,false),b=self(q,true);check(a[0]==(x==card("H7")?2:6)&&b[0]==a[0],"critical full-information result");std::cout<<" self_asc="<<a[0]<<" self_desc="<<b[0];}
  std::cout<<"\n";
 }
 std::mt19937_64 rng(2026120205+hist.size());std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u}){
  std::array<unsigned,32> counts{};
  for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}
  if(support==1)check(counts[card("H7")]==128,"critical choice");
  std::cout<<"budget="<<budget<<" choices=";for(int x=0;x<32;++x)if(rr::legal(v)&bit(x))std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
 }
}
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("S7 S9 CQ DT DJ H7 HT HQ HK HA"),hand("S8 ST C7 C8 C9 CJ CA DK H9 HJ"),hand("SA SK SQ CT CK D7 D8 D9 DQ H8")};
 d.talon=hand("SJ DA");d.own_order=seq("S7 S9 CQ DT DJ H7 HT HQ HK HA SJ DA");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");
 // Kaplun pp201-202. Columns third, first, second. Book abbreviates
 // after 8H,7H and concession; explicit legal witness for remaining cards.
 auto hist=seq("S9 S8 SA DJ DK DQ CQ CJ CT DT ST D7 S7 HJ SK CK HQ C9 H8");
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);
 check(v.actor()==0&&v.tricks==Totals{2,1,3}&&rr::legal(v)==hand("HA HK HT H7"),"critical");
 auto historical=r;
 for(int x:seq("H7 H9 C7 SQ HA C8 D9 HK CA D8 HT"))c::play_raspas(historical,x);
 check(historical.played==30&&historical.tricks==Totals{2,5,3},"source totals");
 // All high hearts transfer no lead: first must take all four remaining tricks.
 for(int x:seq("HA HK HT"))check(greedy(r,x)==Totals{6,1,3},"high heart diagnostic");
 std::cout<<"source_totals_third_first_second=3/2/5 witness_first_second_third=2/5/3\n";
 examine(d,std::vector<int>(hist.begin(),hist.begin()+12),210,hand("D9 D8"),card("S7"));
 examine(d,std::vector<int>(hist.begin(),hist.begin()+16),6,hand("SQ D9 D8"),card("HA"));
 examine(d,hist,1,hand("SQ D9 D8"),card("H7"));
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
