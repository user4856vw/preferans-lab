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
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int card(std::string s){check(s.size()==2,"card length");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string x;in>>x;)v.push_back(card(x));return v;}
Mask hand(const char* s){Mask h=0;for(int x:seq(s)){check(!(h&bit(x)),"duplicate");h|=bit(x);}return h;}
Totals finish(c::Raspas r,int x){c::play_raspas(r,x);while(r.played<30)c::play_raspas(r,c::raspas_bot(r));return r.tricks;}
using Key=std::tuple<std::array<Mask,3>,int,std::vector<int>,Totals>;
struct SelfPlay{
 bool reverse;std::map<Key,Totals> memo;
 Totals solve(c::Raspas r){
   if(r.played==30)return r.tricks;
   Key k{r.p.hand,r.p.leader,r.p.table,r.tricks};if(auto i=memo.find(k);i!=memo.end())return i->second;
   int a=r.p.next(),best=11;Totals t{};Mask m=c::legal_raspas(r);
   while(m){int x=reverse?31-std::countl_zero(m):std::countr_zero(m);m^=bit(x);auto q=r;c::play_raspas(q,x);auto z=solve(q);if(z[a]<best){best=z[a];t=z;}}
   return memo.emplace(k,t).first->second;
 }
};
void examine(const TableDeal& d,const std::vector<int>& hist,unsigned support,bool critical){
 rr::View v;auto r=rr::replay(d,c::Convention::Sochi,hist,v);
 check(v.actor()==2,"actor");
 rr::Sampler sampler(v);check(sampler.count()==support,"support");
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==v.remaining[0]&&std::popcount(b)==v.remaining[1]&&!(a&v.voids[0])&&!(b&v.voids[1]))brute.insert({a,b,v.own});if(!a)break;}
 auto exact=rr::choose(v,support,1,1);check(exact.exact&&exact.worlds==support,"exact metadata");
 unsigned true_count=0;for(unsigned i=0;i<support;++i){auto w=sampler.at(i);actual.insert(w.p.hand);true_count+=w.p.hand==r.p.hand;auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,8,7,1)==rr::choose(v,8,7,1),"hidden-world invariance");}
 check(brute==actual&&actual.size()==support&&true_count==1,"brute support");
 std::cout<<"position="<<hist.size()<<" support="<<support<<" baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 SelfPlay ascending{false,{}},descending{true,{}};
 std::map<int,std::vector<int>> results;
 for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);
   auto q=r;c::play_raspas(q,x);auto a=ascending.solve(q),b=descending.solve(q);
   auto g=finish(r,x);std::array<unsigned,11> histogram{};std::map<int,std::pair<unsigned,unsigned>> length;
   for(unsigned i=0;i<support;++i){auto w=sampler.at(i);int z=finish(w,x)[2];results[x].push_back(z);++histogram[z];int spades=std::popcount(w.p.hand[1]&Mask(255));++length[spades].first;length[spades].second+=z;}
   unsigned sum=0;for(unsigned i=0;i<11;++i)sum+=i*histogram[i];check(sum==exact.sums[x],"rollout sum");
   std::cout<<"card="<<x<<" sum="<<sum<<" actual_greedy="<<g[2]<<" fullinfo_tie_asc="<<a[2]<<" fullinfo_tie_desc="<<b[2]<<" histogram=";
   for(unsigned i=0;i<11;++i)if(histogram[i])std::cout<<i<<":"<<histogram[i]<<",";
   std::cout<<" seat2_remaining_spades_count_sum=";for(auto [k,p]:length)std::cout<<k<<":"<<p.first<<":"<<p.second<<",";std::cout<<"\n";
 }
 if(critical){std::map<int,int> diff;for(unsigned i=0;i<support;++i)++diff[results[card("S7")][i]-results[card("SA")][i]];std::cout<<"paired_S7_minus_SA=";for(auto [k,n]:diff)std::cout<<k<<":"<<n<<",";std::cout<<"\n";}
 std::mt19937_64 rng(2026120203);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u}){
   std::array<unsigned,32> counts{};
   for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}
   std::cout<<"budget="<<budget<<" choices=";for(int x=0;x<32;++x)if(rr::legal(v)&bit(x))std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
 }
 if(critical)std::cout<<"kaplun_preferred="<<(exact.card==card("S7")?"yes":"NO")<<"\n";
}
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("S8 S9 SJ CK CA DT DA H7 HJ HT"),hand("ST C8 CJ CQ D8 D9 DQ DK H9 HA"),hand("S7 SQ SK SA C7 C9 CT D7 DJ HQ")};
 d.talon=hand("H8 HK");d.own_order=seq("S8 S9 SJ CK CA DT DA H7 HJ HT H8 HK");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");
 // Source pp197-198: dealer wins second trick with HK; native Sochi credits
 // seat 1 instead, without changing the tested seat 3 total.
 auto hist=seq("HT HA HQ HJ H9 DJ CA CQ CT CK CJ C9 DA DQ D7 DT D8 C7 S9 ST");rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,hist,v);
 check(v.actor()==2&&v.tricks==Totals{5,1,0}&&rr::legal(v)==hand("SA SK SQ S7"),"critical");
 auto bad=r,good=r;
 // Witness lines for abbreviated concession; historical prefix follows table.
 for(int x:seq("SA S7 SJ C8 S8 D9 SQ SK H7 DK"))c::play_raspas(bad,x);
 for(int x:seq("S7 C8 SQ S8 D9 SK SJ DK SA H7"))c::play_raspas(good,x);
 check(bad.played==30&&good.played==30&&bad.tricks==Totals{6,1,3}&&good.tricks==Totals{5,5,0},"source totals with accounting offsets");
 std::cout<<"historical=5/1/3/1 alternative_witness=4/5/0/1\n";
 examine(d,hist,20,true);
 hist.resize(17);examine(d,hist,70,false);
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
