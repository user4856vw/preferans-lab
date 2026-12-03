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
Position root(){Position p;p.declarer=1;p.trump=2;p.leader=0;
 p.hand={hand("S9 C7 C8 CA D9 DK HT HJ HQ HK"),hand("ST SJ SK D7 D8 DT DQ H7 H9 HA"),hand("SQ S7 S8 SA C9 CT CK DJ DA H8")};
 Mask all=hand("CQ CJ");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published first two tricks and third-trick lead, then concession.
const auto printed=seq("S9 ST SQ S7 DK SJ D9");
using Values=std::map<int,int>;
unsigned compare(const Position& p,int taken,const Values& expected,int optimum){
    check(taken+optimized(p)==optimum&&taken+optimized_uncached(p)==optimum,"position value");
    Values a,b;
    for(auto m:evaluate(p))a.emplace(m.card,taken+m.tricks);
    for(auto m:evaluate_uncached(p))b.emplace(m.card,taken+m.tricks);
    check(a==expected&&a==b&&a.size()==std::popcount(legal(p)),"candidate vector");
    for(auto [x,v]:a)std::cout<<" "<<name(x)<<"="<<v;
    std::cout<<'\n';return a.size();
}
int main(){try{
 load_endgames_from_environment();
 // Independent fixed-deal minimax reference, 62,794,178 calls and
 // 1,997,108 memoized trick-boundary states.
 const std::map<int,Values> expected{
 {0,{{card("S9"),3},{card("HK"),4},{card("HQ"),4},{card("HJ"),4},{card("HT"),4},{card("DK"),4},{card("D9"),4},{card("CA"),4},{card("C8"),4},{card("C7"),4}}},
 {1,{{card("SK"),3},{card("SJ"),3},{card("ST"),3}}},
 {2,{{card("SA"),4},{card("SQ"),3},{card("S8"),5},{card("S7"),5}}},
 {3,{{card("SA"),4},{card("S8"),3},{card("S7"),3},{card("H8"),4},{card("DA"),4},{card("DJ"),4},{card("CK"),4},{card("CT"),4},{card("C9"),4}}},
 {4,{{card("DK"),3},{card("D9"),4}}},
 {5,{{card("SK"),3},{card("SJ"),3}}},
 {6,{{card("HK"),4},{card("HQ"),4},{card("HJ"),4},{card("HT"),4},{card("D9"),3},{card("CA"),4},{card("C8"),4},{card("C7"),4}}},
 {7,{{card("DQ"),3},{card("DT"),3},{card("D8"),3},{card("D7"),3}}}
 };
 Position p=root(),critical;int taken=0;unsigned comparisons=0;
 for(unsigned i=0;i<=printed.size();i++){
    std::cout<<"prefix="<<i<<" seat="<<p.next()+1<<" total=3";
    comparisons+=compare(p,taken,expected.at(i),3);
    if(i==4){critical=p;check(p.next()==0&&taken==0,"critical position");}
    if(i<printed.size()){auto [q,g]=play(p,printed[i]);p=q;taken+=g;}
 }
 // Alternative low ruff: both declarer spade choices yield four.
 auto [q,g]=play(critical,card("D9"));
 std::cout<<"low_ruff";comparisons+=compare(q,g,{{card("SK"),4},{card("SJ"),4}},4);
 auto [r,h]=play(q,card("SJ"));
 std::cout<<"low_ruff_after_SJ";comparisons+=compare(r,g+h,{{card("HK"),4},{card("HQ"),4},{card("HJ"),4},{card("HT"),4},{card("DK"),4},{card("CA"),4},{card("C8"),4},{card("C7"),4}},4);
 // Constructed optimal continuation after the printed concession.
 for(int x:seq("DQ DA SA HK SK DJ CA DT S8 C8 D8 HA H8 HQ H9 CK HJ HT H7 CT C7 D7 C9")){
    auto [z,k]=play(p,x);p=z;taken+=k;check(taken+optimized(p)==3,"witness preserves optimum");
 }
 check(taken==3&&!legal(p),"terminal result");
 std::cout<<"AK-O-002 verified prefixes=8 alternative_prefixes=2 candidate_values="<<comparisons<<" terminal=3\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
