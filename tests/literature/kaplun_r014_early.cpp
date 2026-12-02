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

#include <chrono>
#include <unordered_map>
#include <fstream>
using Clock=std::chrono::steady_clock;
struct Deadline {};
struct Boundary {
 std::array<Mask,3> hands;
 int leader;
 bool operator==(const Boundary&) const=default;
};
struct Hash {
 std::size_t operator()(const Boundary& k) const {
  uint64_t z=(uint64_t(k.hands[0])<<32)|k.hands[1];
  z^=uint64_t(k.hands[2])*0x9e3779b97f4a7c15ULL+uint64_t(k.leader);
  z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
  z=(z^(z>>27))*0x94d049bb133111ebULL;
  return z^(z>>31);
 }
};
// After the first two talon-led tricks, normal follow-suit play applies.
// Previous trick totals are additive constants for each player's own
// objective. Cache only trick boundaries; no card-rank compression.
struct Compact {
 bool reverse;
 Clock::time_point deadline;
 std::unordered_map<Boundary,Totals,Hash> memo;
 uint64_t nodes=0,hits=0;
 static constexpr std::size_t limit=600000;
 void tick(){if((++nodes&65535)==0&&Clock::now()>=deadline)throw Deadline{};}
 int pop(Mask& m) const {int x=reverse?31-std::countl_zero(m):std::countr_zero(m);m^=bit(x);return x;}
 Totals boundary(std::array<Mask,3>& h,int leader){
  tick();if(!(h[0]|h[1]|h[2]))return {};
  Boundary key{h,leader};if(auto i=memo.find(key);i!=memo.end()){++hits;return i->second;}
  Totals z=step(h,leader,0,-1,-1,-1);
  if(memo.size()<limit)memo.emplace(key,z);
  return z;
 }
 Totals step(std::array<Mask,3>& h,int leader,int n,int led,int winning,int winner){
  tick();int actor=(leader+n)%3;Mask m=h[actor];
  if(n){Mask f=m&(Mask(255)<<(8*led));if(f)m=f;}
  int best=11;Totals result{};check(m!=0,"empty legal set");
  while(m){
   int x=pop(m);h[actor]^=bit(x);
   int s=n?led:x/8,w=winning,who=winner;
   if(!n||(x/8==s&&x<w)){w=x;who=actor;}
   Totals z;
   if(n==2){z=boundary(h,who);++z[who];}
   else z=step(h,leader,n+1,s,w,who);
   h[actor]^=bit(x);
   if(z[actor]<best){best=z[actor];result=z;}
  }
  return result;
 }
 Totals candidate(const c::Raspas& r,int x){
  check(r.played>=6&&r.p.table.empty(),"requires ordinary trick boundary");
  int a=r.p.next();check((c::legal_raspas(r)&bit(x))!=0,"illegal root move");
  auto h=r.p.hand;h[a]^=bit(x);auto z=step(h,a,1,x/8,x,a);
  for(int j=0;j<3;++j)z[j]+=r.tricks[j];
  return z;
 }
 void next_world(){if(memo.size()>limit*3/4)memo.clear();}
};
TableDeal deal(){
 TableDeal d;d.leader=0;
 d.hands={hand("S9 SQ C8 CJ DJ DA H7 HJ HQ H9"),hand("SA ST C7 C9 CQ D7 D8 D9 DT DK"),hand("S7 SJ SK CT CK CA DQ H8 HT HK")};
 d.talon=hand("HA S8");d.own_order=seq("S9 SQ C8 CJ DJ DA H7 HJ HQ H9 HA S8");return d;
}
int main(int argc,char** argv){try{
 check(argc==4,"usage: solver shard nshards output.csv");
 unsigned shard=std::stoul(argv[1]),shards=std::stoul(argv[2]);check(shards>0&&shard<shards,"shard index");
 auto d=deal();rr::View v;
 auto r=rr::replay(d,c::Convention::Sochi,seq("H9 SA H8 S9 ST S7 DA DK DQ DJ DT CA SQ CQ SJ"),v);
 rr::Sampler late(v);check(late.count()==6,"late support");
 auto deadline=Clock::now()+std::chrono::seconds(480);
 Compact asc{false,deadline},desc{true,deadline};
 // Differential test against the unchanged, deliberately simple Self oracle,
 // including complete outcome vectors, both policies and every legal root.
 for(unsigned i=0;i<late.count();++i){auto w=late.at(i);Self a{false,{}},b{true,{}};
  for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);auto q=w;c::play_raspas(q,x);
   check(asc.candidate(w,x)==a.solve(q)&&desc.candidate(w,x)==b.solve(q),"compact vs original oracle");
  }
 }
 std::cout<<"late_differential=60 candidate-policy vectors passed\n";
 asc.memo.clear();desc.memo.clear();
 r=rr::replay(d,c::Convention::Sochi,seq("H9 SA H8 S9 ST S7"),v);
 rr::Sampler sampler(v);check(sampler.count()==3003,"early support");
 std::set<std::array<Mask,3>> brute,actual;
 Mask unseen=~(v.own|v.seen|d.talon);
 for(Mask a=unseen;;a=(a-1)&unseen){Mask b=unseen^a;if(std::popcount(a)==v.remaining[1]&&std::popcount(b)==v.remaining[2]&&!(a&v.voids[1])&&!(b&v.voids[2]))brute.insert({v.own,a,b});if(!a)break;}
 for(unsigned i=0;i<sampler.count();++i)actual.insert(sampler.at(i).p.hand);
 check(actual==brute&&actual.size()==3003,"independent support");
 std::ofstream out(argv[3]);check(bool(out),"output open");
 out<<"world,actual,card,greedy,asc0,asc1,asc2,desc0,desc1,desc2\n";
 auto started=Clock::now();unsigned done=0;
 for(unsigned i=shard;i<3003;i+=shards){
  if(Clock::now()>=deadline)break;
  auto w=sampler.at(i);check(rr::public_view(w,v.seen,v.voids)==v,"public view invariance");
  std::ostringstream rows;
  try{
   asc.next_world();desc.next_world();
   for(Mask m=rr::legal(v);m;m&=m-1){int x=std::countr_zero(m);
    auto a=asc.candidate(w,x),b=desc.candidate(w,x),g=greedy(w,x);
    check(a[0]+a[1]+a[2]==10&&b[0]+b[1]+b[2]==10,"trick conservation");
    rows<<i<<','<<(w.p.hand==r.p.hand)<<','<<x<<','<<g[0];
    for(int z:a)rows<<','<<z;
    for(int z:b)rows<<','<<z;
    rows<<'\n';
   }
  }catch(const Deadline&){break;}
  out<<rows.str();out.flush();check(bool(out),"output write");++done;
  if(done==1||done%25==0)std::cout<<"shard="<<shard<<" completed="<<done<<" nodes="<<asc.nodes+desc.nodes<<" elapsed="<<std::chrono::duration<double>(Clock::now()-started).count()<<std::endl;
 }
 unsigned expected=(3003+shards-1-shard)/shards;
 std::cout<<"shard="<<shard<<" completed="<<done<<" expected="<<expected<<" nodes="<<asc.nodes+desc.nodes<<" hits="<<asc.hits+desc.hits<<" elapsed="<<std::chrono::duration<double>(Clock::now()-started).count()<<std::endl;
 // Partial coverage is not a solver error; aggregation explicitly marks it.
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
