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
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("SJ SQ C8 CK DJ DK H8 HT HJ HQ"),hand("ST S8 C9 CT D7 DQ DA H7 HK HA"),hand("S7 S9 SA C7 CJ CQ CA D8 D9 H9")};
 d.talon=hand("SK DT");d.own_order=seq("SJ SQ C8 CK DJ DK H8 HT HJ HQ SK DT");
 Mask all=d.talon;check(std::popcount(all)==2,"talon");for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");
 // Kaplun pp207-208, columns third/first/second. Chronological replay
 // from first-hand lead; final concession completed by legal witness.
 auto hist=seq("SJ ST S9 DJ D7 D9 SQ S8 S7 DK DQ D8 CK CT CQ C8 C9 C7");
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);
 check(v.actor()==1&&v.tricks==Totals{5,1,0}&&rr::legal(v)==hand("HA HK H7 DA"),"critical");
 auto bad=r,good=r;
 for(int x:seq("HA H9 HQ HK SA HJ H7 CA HT H8 DA CJ"))c::play_raspas(bad,x);
 for(int x:seq("H7 H9 H8 SA HQ DA CA HJ HK CJ HT HA"))c::play_raspas(good,x);
 check(bad.played==30&&bad.tricks==Totals{7,3,0},"historical totals");
 check(good.played==30&&good.tricks==Totals{5,1,4},"alternative witness");
 check(v.voids[0]==0&&v.voids[2]==0,"no opponent void");
 rr::Sampler sampler(v);check(sampler.count()==70,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==4&&std::popcount(b)==4&&!(a&v.voids[0])&&!(b&v.voids[2]))brute.insert({a,v.own,b});if(!a)break;}
 auto exact=rr::choose(v,70,1,1);check(exact.exact&&exact.worlds==70&&exact.support==70,"exact metadata");
 std::array<unsigned,32> sums{},ascsum{},descsum{};unsigned truth=0;
 using Values=std::array<int,3>;std::map<int,std::vector<Values>> values;
 std::map<int,std::map<int,std::array<unsigned,4>>> groups;
 for(unsigned i=0;i<70;++i){
  auto w=sampler.at(i);actual.insert(w.p.hand);bool real=w.p.hand==r.p.hand;truth+=real;
  auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,70,7,1)==exact&&rr::choose(alt,8,7,1)==rr::choose(v,8,7,1),"hidden-world invariance");
  int hearts=std::popcount(w.p.hand[0]&(Mask(255)<<8));Self asc{false,{}},desc{true,{}};
  for(int x:seq("HA HK H7 DA")){
    auto q=w;c::play_raspas(q,x);Values z{greedy(w,x)[1],asc.solve(q)[1],desc.solve(q)[1]};
    values[x].push_back(z);sums[x]+=z[0];ascsum[x]+=z[1];descsum[x]+=z[2];
    auto& group=groups[hearts][x];++group[0];for(int j=0;j<3;++j)group[j+1]+=z[j];
    if(real)std::cout<<"actual_card="<<x<<" greedy="<<z[0]<<" self_asc="<<z[1]<<" self_desc="<<z[2]<<"\n";
  }
 }
 check(actual==brute&&actual.size()==70&&truth==1,"brute support");
 check(exact.card==card("HK")&&c::raspas_bot(r)==card("H7"),"baseline and native choice");
 std::map<int,std::array<unsigned,3>> independent{{card("HA"),{220,180,176}},{card("HK"),{208,180,176}},{card("H7"),{244,256,236}},{card("DA"),{252,244,244}}};
 for(auto [x,z]:independent){
  check(sums[x]==z[0]&&ascsum[x]==z[1]&&descsum[x]==z[2]&&exact.sums[x]==sums[x],"independent Python sum");
  std::cout<<"card="<<x<<" greedy_sum="<<sums[x]<<" self_asc_sum="<<ascsum[x]<<" self_desc_sum="<<descsum[x];
  for(int j=0;j<3;++j){std::map<int,unsigned> h;for(auto val:values[x])++h[val[j]];std::cout<<" hist"<<j<<"=";for(auto [k,n]:h)std::cout<<k<<":"<<n<<",";}
  std::cout<<"\n";
 }
 for(auto [length,g]:groups)for(auto [x,z]:g)std::cout<<"first_hearts="<<length<<" card="<<x<<" count="<<z[0]<<" greedy_sum="<<z[1]<<" self_asc_sum="<<z[2]<<" self_desc_sum="<<z[3]<<"\n";
 for(int x:seq("HA HK DA"))for(int j=0;j<3;++j){std::map<int,unsigned> delta;for(unsigned i=0;i<70;++i)++delta[values[card("H7")][i][j]-values[x][i][j]];std::cout<<"paired_H7_minus="<<x<<" model="<<j<<" histogram=";for(auto [k,n]:delta)std::cout<<k<<":"<<n<<",";std::cout<<"\n";}
 std::cout<<"historical_first_second_third=7/3/0 alternative_witness=5/1/4 support=70 baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 std::mt19937_64 rng(2026120209);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u}){
  std::array<unsigned,32> counts{};
  for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}
  if(budget>=70)check(counts[card("HK")]==128,"exact seed invariance");
  std::cout<<"budget="<<budget<<" choices=";for(int x:seq("HA HK H7 DA"))std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
 }
 // Strategic disagreement is a diagnostic finding, not a mechanical failure.
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
