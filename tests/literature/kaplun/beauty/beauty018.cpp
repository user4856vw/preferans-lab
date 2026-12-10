#include "engine.hpp"
#include <iostream>
#include <sstream>
#include <string>
#include <bit>
#include <array>
#include <map>
#include <chrono>
#include <set>
#include <tuple>
#include <stdexcept>
using namespace pref;
int card(std::string s){return 8*std::string("SHDC").find(s[0])+std::string("AKQJT987").find(s[1]);}
std::string name(int c){return std::string{ "SHDC"[c/8],"AKQJT987"[c%8]};}
Mask hand(const char* s){Mask m=0;std::istringstream in(s);for(std::string c;in>>c;)m|=bit(card(c));return m;}
// Independent search recurrence, no production search or pruning.
using Key=std::tuple<std::array<Mask,3>,int,int,int,bool,std::vector<int>>;
Key key(Position p){return {p.hand,p.leader,p.declarer,p.trump,p.misere,p.table};}
std::map<Key,int> memo;
std::set<Key> seen;
unsigned long long nodes=0,hits=0,duplicates=0,audits=0,replay_nodes=0,uncached_calls=0,cached_calls=0,plain_nodes=0;
std::set<Key> audited;
std::array<unsigned long long,11> witness_totals{};
unsigned trace_lines=0;
constexpr unsigned trace_limit=128;
auto start=std::chrono::steady_clock::now();
void budget(){if(std::chrono::steady_clock::now()-start>std::chrono::seconds(80))throw std::runtime_error("experiment deadline exceeded");}
int uncached(Position p){++uncached_calls;budget();return optimized_uncached(p);}
int cached(Position p){++cached_calls;budget();return optimized(p);}
int reference(Position p){
  ++nodes;
  if(nodes%4096==0 && (nodes>20000000 || std::chrono::steady_clock::now()-start>std::chrono::seconds(60)))throw std::runtime_error("reference budget exceeded");
  auto k=key(p);auto it=memo.find(k);if(it!=memo.end()){++hits;return it->second;}
  Mask m=legal(p);if(!m)return 0;
  bool max=p.next()==p.declarer;int best=max?-1:11;
  for(;m;m&=m-1){auto [q,g]=play(p,std::countr_zero(m));int v=g+reference(q);best=max?std::max(best,v):std::min(best,v);}
  memo.emplace(std::move(k),best);return best;
}
int plain(Position p){
  ++plain_nodes;if(plain_nodes%4096==0)budget();
  Mask m=legal(p);if(!m)return 0;
  bool max=p.next()==p.declarer;int best=max?-1:11;
  for(;m;m&=m-1){auto [q,g]=play(p,std::countr_zero(m));int v=g+plain(q);best=max?std::max(best,v):std::min(best,v);}
  return best;
}
void audit(Position p,int gained,std::string label,bool ref){
  ++audits;if(!audited.insert(key(p)).second)++duplicates;
  int v=uncached(p);
  if(v!=cached(p))throw std::runtime_error("cache mismatch: "+label);
  if(ref&&seen.insert(key(p)).second&&reference(p)!=v)throw std::runtime_error("reference mismatch: "+label);
  bool emit=trace_lines<trace_limit;
  if(emit){++trace_lines;std::cout<<label<<" actor "<<p.next()<<" total "<<gained+v<<" options";}
  for(Mask m=legal(p);m;m&=m-1){int c=std::countr_zero(m);auto [q,g]=play(p,c);int value=gained+g+uncached(q);if(emit)std::cout<<" "<<name(c)<<":"<<value;}
  if(emit)std::cout<<"\n";
}
void forced(Position p,int gained,int depth,const std::vector<int>& seq,std::set<int>& values){
  if(depth==int(seq.size())){values.insert(gained+cached(p));return;}
  for(Mask m=legal(p);m;m&=m-1){int c=std::countr_zero(m);if(seq[depth]>=0&&seq[depth]!=c)continue;
    auto [q,g]=play(p,c);forced(q,gained+g,depth+1,seq,values);}
}
int main(){
  std::cout << std::unitbuf;
  try {
  Position p;p.trump=3;p.declarer=2;p.leader=0;
  // Seat order West, East, South (West leads to East).
  p.hand={hand("SJ ST S8 HA H9 H7 DT CA CQ CT"),hand("S9 HK HQ HT DK DQ DJ D9 D8 C9"),hand("SA SK SQ S7 DA D7 CK CJ C8 C7")};
  Mask dead=hand("HJ H8");
  if((p.hand[0]|p.hand[1]|p.hand[2]|dead)!=Mask(0xffffffffu))throw std::runtime_error("deck");
  validate(p);for(auto m:p.hand)if(std::popcount(m)!=10)throw std::runtime_error("inventory");
  for(int leader:{0,2,1}){
    p.leader=leader;audit(p,0,"root "+std::to_string(leader),false);
    int v=cached(p);if((leader==0&&v!=6)||(leader==2&&v!=7))throw std::runtime_error("root expectation mismatch");
  }
  p.leader=0;
  for(const char* lead:{"HA","H9","H7"}){
    auto [q,g]=play(p,card(lead));
    for(Mask m=legal(q);m;m&=m-1){int c=std::countr_zero(m);auto [z,h]=play(q,c);
      for(Mask n=legal(z);n;n&=n-1){int d=std::countr_zero(n);auto [w,k]=play(z,d);audit(w,g+h+k,std::string("heart ")+lead+" "+name(c)+" "+name(d),false);}
    }
    for(auto const& continuation:std::vector<std::vector<int>>{{card("DA"),-1,-1,card("D7")},{card("SA"),-1,-1,card("SK")},{card("C7")},{card("C8")}}){
      std::vector<int> seq={card(lead),-1,-1};seq.insert(seq.end(),continuation.begin(),continuation.end());std::set<int> values;forced(p,0,0,seq,values);
      std::cout<<"continuation "<<lead<<" "<<name(continuation.front())<<" totals";for(int v:values)std::cout<<" "<<v;std::cout<<"\n";
    }
  }
  // Deterministic legal rollouts to bounded four-trick subgames.
  unsigned seed=18001;
  for(int i=0;i<32;++i){
    Position q=p;int gained=0;
    for(int j=0;j<18;++j){
      Mask m=legal(q);seed=1664525u*seed+1013904223u;
      unsigned n=seed%std::popcount(m);while(n--)m&=m-1;
      auto [z,g]=play(q,std::countr_zero(m));q=z;gained+=g;
    }
    audit(q,gained,"reference "+std::to_string(i),true);
  }
  unsigned checked=0;
  for(auto const& [k,v]:memo){auto const& [hands,leader,declarer,trump,misere,table]=k;
    if(table.empty()&&std::popcount(hands[0])==3){Position q;q.hand=hands;q.leader=leader;q.declarer=declarer;q.trump=trump;q.misere=misere;q.table=table;if(plain(q)!=v)throw std::runtime_error("plain mismatch");if(++checked==128)break;}}
  if(!checked)throw std::runtime_error("no reference checks");
  std::cout<<"stats nodes "<<nodes<<" hits "<<hits<<" memo "<<memo.size()<<" plain "<<checked<<" audits "<<audits<<" uncached "<<uncached_calls<<" cached "<<cached_calls<<" plain_nodes "<<plain_nodes<<" elapsed_ms "<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()<<std::endl;
  } catch(const std::exception& e){std::cerr<<"failure: "<<e.what()<<" nodes "<<nodes<<" hits "<<hits<<" audits "<<audits<<std::endl;return 1;}
}
