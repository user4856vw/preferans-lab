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
Position root(){Position p;p.declarer=1;p.trump=0;p.leader=0;
 p.hand={hand("S8 SK SA C7 C9 D8 DJ DA H8 HK"),hand("S7 S9 SJ SQ CJ CA H9 HJ HQ HA"),hand("ST CT CQ CK D7 D9 DQ DK H7 HT")};
 Mask all=hand("C8 DT");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published columns third/dealer/first/second. Dealer has no cards.
// First four full tricks and two plays of fifth; then concession.
const auto printed=seq("D8 S7 DQ HA H7 H8 H9 HT HK DA S9 D7 HJ ST");
using Values=std::map<int,int>;
Values parse(const char* str){Values out;std::istringstream s(str);std::string x;while(s>>x){check(x.size()==4&&x[2]=='=',"expected token");check(out.emplace(card(x.substr(0,2)),x[3]-'0').second,"duplicate expected");}return out;}
unsigned compare(const Position& p,int taken,int value,const char* expected){
    check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"position value");
    Values a,b;
    for(auto m:evaluate(p))a.emplace(m.card,taken+m.tricks);
    for(auto m:evaluate_uncached(p))b.emplace(m.card,taken+m.tricks);
    if(a!=parse(expected)||a!=b||a.size()!=std::popcount(legal(p))){
        std::cerr<<"candidate vector expected: "<<expected<<" actual:";
        for(auto [x,v]:a)std::cerr<<" "<<name(x)<<"="<<v;
        std::cerr<<" uncached:";
        for(auto [x,v]:b)std::cerr<<" "<<name(x)<<"="<<v;
        std::cerr<<"\n";
        throw std::runtime_error("candidate vector");
    }
    if(std::popcount(p.hand[0]|p.hand[1]|p.hand[2])<=12)check(taken+exhaustive(p)==value,"late exhaustive");
    for(auto [x,v]:a)std::cout<<" "<<name(x)<<"="<<v;
    std::cout<<'\n';return a.size();
}
int main(){try{
 load_endgames_from_environment();
 // Independent fixed-deal minimax: 54,943,976 calls,
 // 1,757,005 memoized trick-boundary states.
 const std::array<const char*,15> expected{"SA=4 SK=4 S8=6 HK=6 H8=6 DA=4 DJ=4 D8=4 C9=5 C7=5",
 "SQ=4 SJ=4 S9=4 S7=4",
 "DK=4 DQ=4 D9=4 D7=4",
 "SQ=4 SJ=4 S9=3 HA=4 HQ=4 HJ=4 H9=4 CA=4 CJ=4",
 "HT=4 H7=4",
 "HK=6 H8=4",
 "SQ=4 SJ=4 S9=3 HQ=4 HJ=4 H9=4 CA=4 CJ=4",
 "HT=4",
 "HK=4",
 "SA=4 SK=4 S8=6 DA=5 DJ=5 C9=5 C7=5",
 "SQ=5 SJ=5 S9=5",
 "DK=5 D9=5 D7=5",
 "SQ=4 SJ=4 HQ=5 HJ=5 CA=4 CJ=3",
 "ST=5",
 "SA=5 SK=5 S8=5"};
 const std::array<const char*,13> extra{"SQ=4 SJ=4 S9=4",
 "ST=4",
 "SK=4 S8=6 DA=4 DJ=5 C9=5 C7=5",
 "SQ=4 S9=4",
 "DK=5 D9=4 D7=4",
 "SQ=4 HQ=4 HJ=4 CA=4 CJ=4",
 "DK=5 D9=5 CK=4 CQ=4 CT=4",
 "SK=5 S8=4",
 "SK=4 DJ=5 C9=5 C7=5",
 "SQ=4",
 "DK=5 D9=5 CK=4 CQ=4",
 "DJ=4 C9=6 C7=6",
 "HJ=4 CA=3 CJ=4"};
 auto p=root();Position critical;int taken=0;unsigned comparisons=0;
 auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;};
 for(unsigned i=0;i<=printed.size();i++){
    std::cout<<"prefix="<<i<<" seat="<<p.next()+1<<" already="<<taken;
    comparisons+=compare(p,taken,i<=9?4:5,expected[i]);
    if(i==9)critical=p;
    if(i<printed.size())step(printed[i]);
 }
 // Constructed minimax completion, not further historical record.
 for(int x:seq("SA SK SQ DK DJ SJ D9 HQ CK S8 C9 CA CT CJ CQ C7")){
    step(x);check(taken+optimized(p)==5,"historical witness");
 }
 check(taken==5&&!legal(p),"historical terminal");
 p=critical;taken=2;step(card("SK"));
 std::cout<<"king_first";comparisons+=compare(p,taken,4,"SQ=4 SJ=4 S9=4");
 p=critical;taken=2;
 // Author's A-spade then A-diamond plan, with constructed optimal
 // responses; third hand discards clubs on heart and king of spades.
 auto plan=seq("SA SJ ST DA S9 D7 HQ CT S8 SK SQ CQ DJ HJ DK D9 C9 CJ CK C7 CA");
 std::array<int,4> composition{1,1,0,0}; // first three tricks: S7, HA
 for(unsigned i=0;i<plan.size();i++){
    Position before=p;int old=taken;step(plan[i]);
    check(taken+optimized(p)==4&&taken+optimized_uncached(p)==4,"corrected line value");
    if(taken>old){
      int x=p.leader==(before.leader+2)%3?plan[i]:before.table[(p.leader+3-before.leader)%3];
      ++composition[x/8];
    }
    if(i<extra.size()){std::cout<<"alternative_prefix="<<i+1<<" seat="<<p.next()+1;comparisons+=compare(p,taken,4,extra[i]);}
    if(i==14){std::cout<<"alternative_diamond_continuation";comparisons+=compare(p,taken,4,"D9=4 CK=5");}
 }
 check(taken==4&&!legal(p)&&composition==std::array<int,4>{2,1,0,1},"corrected terminal and composition");
 check(comparisons==111,"coverage");
 std::cout<<"AK-O-005 verified prefixes=15 alternative_vectors=15 candidate_values="<<comparisons<<" terminal=5/4 composition=2S/1H/0D/1C\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
