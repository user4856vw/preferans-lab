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
Position root(){Position p;p.declarer=0;p.trump=1;p.leader=0;
 p.hand={hand("CT CJ CA DT DQ DA H8 H9 HK HA"),hand("S8 S9 SQ SK SA C7 CK D9 DJ H7"),hand("ST C8 C9 CQ D7 D8 DK HJ HQ HT")};
 Mask all=hand("SJ S7");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Kaplun II p223 no.17: header erroneously says seat 2 plays.
// Auction, holdings, recorded play and commentary identify seat 1.
const auto printed=seq("HA H7 HT CT CK C8 SA ST H8");
// Author's described DA-DQ plan, with legal opponent responses constructed
// independently. This is not a continuation of the published trick record.
const auto plan=seq("DA DJ D7 DQ D9 DK HQ HK SK DT SQ D8 H9 S9 HJ CQ CA C7 CJ S8 C9");
using Values=std::map<int,int>;
Values parse(const char* str){Values out;std::istringstream s(str);std::string x;while(s>>x){check(x.size()==4&&x[2]=='=',"expected token");check(out.emplace(card(x.substr(0,2)),x[3]-'0').second,"duplicate expected");}return out;}
unsigned compare(const Position& p,int taken,const char* expected){
    check(taken+optimized(p)==7&&taken+optimized_uncached(p)==7,"position value");
    Values a,b;
    for(auto m:evaluate(p))a.emplace(m.card,taken+m.tricks);
    for(auto m:evaluate_uncached(p))b.emplace(m.card,taken+m.tricks);
    check(a==parse(expected)&&a==b&&a.size()==std::popcount(legal(p)),"candidate vector");
    for(auto [x,v]:a)std::cout<<" "<<name(x)<<"="<<v;
    std::cout<<'\n';return a.size();
}
int main(){try{
 load_endgames_from_environment();
 // Independent fixed-deal minimax: 42,447,793 calls; 1,291,842 memoized
 // trick-boundary states. Expected vectors not obtained from production.
 const std::array<const char*,10> expected{
 "HA=7 HK=7 H9=6 H8=6 DA=7 DQ=6 DT=6 CA=6 CJ=6 CT=6",
 "H7=7",
 "HQ=7 HJ=7 HT=7",
 "HK=7 H9=6 H8=6 DA=7 DQ=6 DT=6 CA=6 CJ=7 CT=7",
 "CK=7 C7=7",
 "CQ=7 C9=7 C8=7",
 "SA=7 SK=7 SQ=7 S9=7 S8=7 DJ=7 D9=7 C7=7",
 "ST=7",
 "HK=6 H9=7 H8=7",
 "HK=7 H9=6 DA=7 DQ=7 DT=6 CA=6 CJ=6"
 };
 const std::array<const char*,6> extra{
 "DJ=7 D9=7","DK=8 D8=7 D7=7",
 "HK=6 H9=6 DQ=7 DT=7 CA=6 CJ=6","D9=7","DK=7 D8=7",
 "HQ=7 HJ=7 D8=7 CQ=7 C9=7"
 };
 auto p=root();int taken=0;unsigned comparisons=0;
 std::array<int,3> winners{};
 auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;if(p.table.empty())++winners[p.leader];};
 for(unsigned i=0;i<=printed.size();i++){
    std::cout<<"prefix="<<i<<" seat="<<p.next()+1<<" already="<<taken;
    comparisons+=compare(p,taken,expected[i]);
    if(i<printed.size())step(printed[i]);
 }
 for(unsigned i=0;i<plan.size();i++){
    step(plan[i]);
    check(taken+optimized(p)==7&&taken+optimized_uncached(p)==7,"plan preserves value");
    if(i<extra.size()){std::cout<<"plan_prefix="<<i+1<<" seat="<<p.next()+1;comparisons+=compare(p,taken,extra[i]);}
    if(std::popcount(p.hand[0]|p.hand[1]|p.hand[2])<=12)check(taken+exhaustive(p)==7,"late exhaustive");
 }
 check(taken==7&&!legal(p)&&winners==std::array<int,3>{7,1,2},"terminal witness");
 check(comparisons==66,"expected coverage");
 std::cout<<"AK-O-003 verified prefixes=10 plan_vectors=6 candidate_values="<<comparisons<<" terminal=7/1/2\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
