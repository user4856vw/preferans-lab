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
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("SA S9 S7 HA DK D9 D7 CK CJ C8"),hand("SK SJ ST HK H7 DQ DT CA CT C7"),hand("SQ S8 HQ HJ HT H9 DJ D8 CQ C9")};
 d.talon=hand("DA H8");d.own_order=seq("SA S9 S7 HA DK D9 D7 CK CJ C8 DA H8");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");
 // Kaplun pp199-200: table columns ordered third, first, second.
 // Talon is not a competing hand in the recorded three-player game.
 auto hist=seq("D9 DQ DJ HA HK HQ S9 SJ S8 DT D8 D7 H7 HT CK SQ SA ST S7 SK CQ");
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);
 check(v.actor()==1&&v.tricks==Totals{2,4,1}&&rr::legal(v)==hand("CA CT C7"),"critical");
 auto historical=r,alternative=r;
 for(int x:seq("CT C9 C8 C7 HJ CJ DK CA H9"))c::play_raspas(historical,x);
 // Constructed legal witness for alternative, not a quoted complete line.
 for(int x:seq("C7 C9 C8 HJ DK CA H9 CJ CT"))c::play_raspas(alternative,x);
 check(historical.played==30&&historical.tricks==Totals{4,5,1},"historical totals");
 check(alternative.played==30&&alternative.tricks==Totals{2,4,4},"alternative totals");
 rr::Sampler sampler(v);check(sampler.count()==4,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==3&&std::popcount(b)==3&&!(a&v.voids[0])&&!(b&v.voids[2]))brute.insert({a,v.own,b});if(!a)break;}
 auto exact=rr::choose(v,8,1,1);check(exact.exact&&exact.worlds==4&&exact.support==4,"exact metadata");
 unsigned truth=0;std::array<unsigned,32> sums{},asc{},desc{};std::set<int> extras;
 for(unsigned i=0;i<4;++i){
   auto w=sampler.at(i);actual.insert(w.p.hand);truth+=w.p.hand==r.p.hand;
   auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,8,1,1)==exact,"hidden-world invariance");
   Mask extra=w.p.hand[2]&~hand("HJ H9");check(std::has_single_bit(extra)&&((w.p.hand[2]&hand("HJ H9"))==hand("HJ H9")),"heart deduction");
   int e=std::countr_zero(extra);extras.insert(e);
   std::cout<<"extra="<<e;
   for(int x:seq("C7 CT CA")){auto q=w;c::play_raspas(q,x);auto g=greedy(w,x),a=self(q,false),b=self(q,true);sums[x]+=g[1];asc[x]+=a[1];desc[x]+=b[1];
     std::cout<<" card="<<x<<" greedy="<<g[1]<<" self_asc="<<a[1]<<" self_desc="<<b[1];}
   std::cout<<"\n";
 }
 check(actual==brute&&actual.size()==4&&truth==1&&extras==std::set<int>{card("DK"),card("CJ"),card("C9"),card("C8")},"brute support");
 for(int x:seq("C7 CT CA")){check(sums[x]==exact.sums[x],"rollout sum");std::cout<<"card="<<x<<" sum="<<sums[x]<<" self_asc_sum="<<asc[x]<<" self_desc_sum="<<desc[x]<<" actual_greedy="<<greedy(r,x)[1]<<"\n";}
 std::cout<<"historical=4/5/1 alternative_witness=2/4/4 support=4 baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 std::mt19937_64 rng(2026120204);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u}){
   std::array<unsigned,32> counts{};
   for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}
   std::cout<<"budget="<<budget<<" choices=";for(int x:seq("C7 CT CA"))std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
 }
 std::cout<<"kaplun_preferred="<<(exact.card==card("C7")?"yes":"NO")<<"\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
