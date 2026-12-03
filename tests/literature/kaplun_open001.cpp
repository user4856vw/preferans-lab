#include "engine.hpp"
#include "packed_endgame.hpp"
#include "training.hpp"
#include <iostream>
#include <sstream>
#include <map>
#include <bit>
using namespace pref;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
int card(std::string s){check(s.size()==2,"card length");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(8*a+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> out;for(std::string x;in>>x;)out.push_back(card(x));return out;}
Mask hand(const char* s){Mask out=0;for(int x:seq(s)){check(!(out&bit(x)),"duplicate");out|=bit(x);}return out;}
std::string name(int x){return std::string(1,"SHDC"[x/8])+std::string(1,"AKQJT987"[x%8]);}
Position root(){Position p;p.declarer=2;p.trump=3;p.leader=0;
 p.hand={hand("SA SK SQ S8 CQ CJ DJ D8 HA H8"),hand("ST S7 C8 C7 DQ DT D9 HQ HT H9"),hand("CA CK CT C9 DA DK D7 HK HJ H7")};
 Mask all=hand("SJ S9");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Kaplun Volume II, pp220-221. Chronological cards, not table column order.
const auto printed=seq("SA S7 C9 CA CJ C7 CK CQ C8 DA D8 D9 DK DJ DT HK HA H9");
int main(){try{
 load_endgames_from_environment();
 // Exact expected vectors from independent complete minimax with boundary
 // memoization (31,680,002 calls, 1,231,998 stored trick-boundary states).
 const std::map<int,std::map<int,int>> expected{
  {0,{{card("SA"),7},{card("SK"),7},{card("SQ"),7},{card("S8"),7},{card("HA"),8},{card("H8"),8},{card("DJ"),7},{card("D8"),7},{card("CQ"),7},{card("CJ"),7}}},
  {1,{{card("ST"),7},{card("S7"),7}}},
  {2,{{card("CA"),7},{card("CK"),7},{card("CT"),7},{card("C9"),7}}},
  {3,{{card("HK"),6},{card("HJ"),6},{card("H7"),6},{card("DA"),7},{card("DK"),7},{card("D7"),6},{card("CA"),7},{card("CK"),7},{card("CT"),5}}},
  {4,{{card("CQ"),7},{card("CJ"),7}}},
  {5,{{card("C8"),7},{card("C7"),7}}},
  {6,{{card("HK"),6},{card("HJ"),6},{card("H7"),6},{card("DA"),7},{card("DK"),7},{card("D7"),6},{card("CK"),7},{card("CT"),5}}},
  {7,{{card("CQ"),7}}},
  {8,{{card("C8"),7}}},
  {9,{{card("HK"),6},{card("HJ"),6},{card("H7"),6},{card("DA"),7},{card("DK"),7},{card("D7"),6},{card("CT"),6}}},
  {10,{{card("DJ"),7},{card("D8"),7}}},
  {11,{{card("DQ"),7},{card("DT"),7},{card("D9"),7}}},
  {12,{{card("HK"),6},{card("HJ"),6},{card("H7"),6},{card("DK"),7},{card("D7"),6},{card("CT"),6}}},
  {13,{{card("DJ"),7}}},
  {14,{{card("DQ"),7},{card("DT"),7}}},
  {15,{{card("HK"),7},{card("HJ"),6},{card("H7"),6},{card("D7"),6},{card("CT"),6}}},
  {16,{{card("HA"),7},{card("H8"),7}}},
  {17,{{card("HQ"),7},{card("HT"),7},{card("H9"),7}}},
  {18,{{card("SK"),7},{card("SQ"),7},{card("S8"),7},{card("H8"),7}}}
 };
 auto p=root();int taken=0;unsigned comparisons=0;
 for(unsigned i=0;i<=printed.size();i++){
    check(taken+optimized(p)==7&&taken+optimized_uncached(p)==7,"prefix value");
    auto a=evaluate(p),b=evaluate_uncached(p);std::map<int,int> x,y;
    for(auto m:a)x.emplace(m.card,taken+m.tricks);
    for(auto m:b)y.emplace(m.card,taken+m.tricks);
    check(x==expected.at(i)&&y==x&&x.size()==std::popcount(legal(p)),"exact per-move parity");
    comparisons+=x.size();
    if(i>=15)check(taken+exhaustive(p)==7,"independent native exhaustive");
    std::cout<<"prefix="<<i<<" seat="<<p.next()+1<<" already="<<taken<<" total=7";
    for(auto [c,v]:x)std::cout<<" "<<name(c)<<"="<<v;
    std::cout<<'\n';
    if(i==15)check(taken==5&&p.next()==2,"critical root");
    if(i<printed.size()){auto [q,g]=play(p,printed[i]);p=q;taken+=g;}
 }
 // Constructed optimal continuation, NOT a further published record.
 for(int c:seq("SK ST CT D7 SQ DQ HQ H7 H8 HT HJ S8")){
    auto [q,g]=play(p,c);p=q;taken+=g;check(taken+optimized(p)==7,"witness preserves value");
 }
 check(taken==7&&!legal(p),"terminal seven");
 std::cout<<"AK-O-001 verified prefixes=19 candidate_values="<<comparisons<<" terminal=7\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
