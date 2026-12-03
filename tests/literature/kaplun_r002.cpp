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
int main(){try{
 TableDeal d;d.leader=0;
 d.hands={hand("S7 S9 SJ SA CA C8 D8 D9 DT HJ"),hand("S8 SQ C7 CT D7 DJ DQ DK DA H8"),hand("ST SK C9 CQ CJ H7 H9 HT HK HA")};
 d.talon=hand("CK HQ");d.own_order=seq("S7 S9 SJ SA CA C8 D8 D9 DT HJ CK HQ");
 Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");
 // Source pp194-196: dealer takes first two tricks. Native Sochi assigns
 // these to active seats 3 and 1, respectively; the tested seat 2 is unchanged.
 auto hist=seq("C8 CT CQ HJ H8 HT CA C7 CJ DT DA SK");rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,hist,v);
 check(v.actor()==1&&v.tricks==Totals{2,1,1}&&rr::legal(v)==hand("SQ S8 DK DQ DJ D7"),"critical");
 auto safe=r,risky=r;
 // Legal witness lines for the book's abbreviated ending, not a transcription.
 for(int x:seq("S8 ST S9 HA SA SQ HK SJ DK H9 S7 DQ H7 D9 DJ C9 D8 D7"))c::play_raspas(safe,x);
 for(int x:seq("SQ ST S9 S8 HA SA SJ DK HK S7 D7 H9 D9 DQ H7 DJ C9 D8"))c::play_raspas(risky,x);
 check(safe.played==30&&risky.played==30&&safe.tricks==Totals{2,1,7}&&risky.tricks==Totals{5,4,1},"source totals with accounting offsets");
 rr::Sampler sampler(v);check(sampler.count()==210,"support");
 // Independent brute force of all allocations, then comparison with native sampler.
 Mask unseen=~(v.own|v.seen|d.talon);std::set<std::array<Mask,3>> brute,actual;
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==6&&std::popcount(b)==6&&!(a&v.voids[0])&&!(b&v.voids[2]))brute.insert({a,v.own,b});if(!a)break;}
 auto exact=rr::choose(v,210,1,1);check(exact.exact&&exact.worlds==210,"exact metadata");
 unsigned true_count=0;for(unsigned i=0;i<210;++i){auto w=sampler.at(i);actual.insert(w.p.hand);true_count+=w.p.hand==r.p.hand;check(rr::public_view(w,v.seen,v.voids)==v,"invariance");}
 check(brute==actual&&actual.size()==210&&true_count==1,"brute support");
 for(unsigned i=0;i<210;++i){auto w=sampler.at(i);auto alt=rr::public_view(w,v.seen,v.voids);check(rr::choose(alt,8,7,1)==rr::choose(v,8,7,1),"hidden-world decision invariance");}
 std::cout<<"historical_safe=2/1/1/6 historical_risky=2/4/4/0 support=210 baseline="<<c::raspas_bot(r)<<" exact_choice="<<exact.card<<"\n";
 SelfPlay ascending{false,{}},descending{true,{}};
 std::map<int,std::vector<int>> results;
 for(int x:seq("S8 SQ DK DQ DJ D7")){
   auto q=r;c::play_raspas(q,x);auto a=ascending.solve(q),b=descending.solve(q);
   auto g=finish(r,x);std::array<unsigned,11> histogram{};std::map<int,std::pair<unsigned,unsigned>> length;
   for(unsigned i=0;i<210;++i){auto w=sampler.at(i);int z=finish(w,x)[1];results[x].push_back(z);++histogram[z];int spades=1+std::popcount(w.p.hand[2]&Mask(255));++length[spades].first;length[spades].second+=z;}
   unsigned sum=0;for(unsigned i=0;i<11;++i)sum+=i*histogram[i];check(sum==exact.sums[x],"rollout sum");
   std::cout<<"card="<<x<<" sum="<<sum<<" actual_greedy="<<g[1]<<" fullinfo_tie_asc="<<a[1]<<" fullinfo_tie_desc="<<b[1]<<" histogram=";
   for(unsigned i=0;i<11;++i)if(histogram[i])std::cout<<i<<":"<<histogram[i]<<",";
   std::cout<<" length_count_sum=";for(auto [k,p]:length)std::cout<<k<<":"<<p.first<<":"<<p.second<<",";std::cout<<"\n";
 }
 for(int x:seq("SQ DK D7")){std::map<int,int> diff;for(unsigned i=0;i<210;++i)++diff[results[card("S8")][i]-results[x][i]];std::cout<<"paired_S8_minus="<<x<<" histogram=";for(auto [k,n]:diff)std::cout<<k<<":"<<n<<",";std::cout<<"\n";}
 std::mt19937_64 rng(2026120202);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
 for(unsigned budget:{8u,32u,128u,210u}){
   std::array<unsigned,32> counts{};
   for(auto seed:seeds){auto a=rr::choose(v,budget,seed,1);++counts[a.card];auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial reference");check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker equality");}
   std::cout<<"budget="<<budget<<" choices=";for(int x:seq("S8 SQ DK DQ DJ D7"))std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
 }
 std::cout<<"kaplun_preferred="<<(exact.card==card("S8")?"yes":"NO")<<"\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
