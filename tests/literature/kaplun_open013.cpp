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
Position root(){Position p;p.declarer=1;p.trump=1;p.leader=0;
 p.hand={hand("S8 SQ SK C8 CT CQ CA H7 H8 DT"),hand("SA C7 CJ CK DK DA H9 HT HJ HK"),hand("S7 S9 ST C9 D7 D8 DJ DQ HQ HA")};
 Mask all=hand("SJ D9");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published columns third/first/second. Five full tricks, then concession.
const auto printed=seq("DT DA D7 HT HQ H7 HA H8 H9 DQ C8 DK HK S7 CT");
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
 // Independent fixed-deal threshold minimax, all candidate values and
 // witnesses actually computed locally: 4,418,624 calls, 300,897 cached
 // trick-boundary/threshold entries, including alternative continuations.
 const std::vector<std::string> hist{"SK=5 SQ=5 S8=5 H8=5 H7=5 DT=5 CA=6 CQ=7 CT=7 C8=7",
 "DA=5 DK=5",
 "DQ=5 DJ=5 D8=5 D7=5",
 "SA=5 HK=5 HJ=5 HT=5 H9=5 DK=4 CK=5 CJ=5 C7=4",
 "HA=5 HQ=5",
 "H8=5 H7=5",
 "ST=5 S9=5 S7=5 HA=5 DQ=5 DJ=5 D8=5 C9=6",
 "H8=5",
 "HK=5 HJ=5 H9=5",
 "ST=5 S9=5 S7=5 DQ=5 DJ=5 D8=5 C9=6",
 "SK=5 SQ=5 S8=5 CA=6 CQ=6 CT=5 C8=5",
 "DK=5",
 "SA=5 HK=5 HJ=5 CK=5 CJ=5 C7=5",
 "ST=5 S9=5 S7=5 DJ=5 D8=5 C9=5",
 "SK=5 SQ=5 S8=5 CA=7 CQ=7 CT=6",
 "SA=5 HJ=5 CK=6 CJ=6 C7=6"};
 const std::vector<std::string> alt7{"HK=5 HJ=5 HT=5 H9=5",
 "HA=6 HQ=5",
 "ST=5 S9=5 S7=5 HA=5 DQ=5 DJ=5 D8=5 D7=5 C9=6",
 "H8=5",
 "HK=5 HJ=5 HT=5",
 "ST=5 S9=5 S7=5 DQ=5 DJ=5 D8=5 D7=5 C9=6"};
 const std::vector<std::string> alt8{"HK=5 HJ=5 HT=5 H9=5",
 "HA=6 HQ=5",
 "ST=5 S9=5 S7=5 HA=5 DQ=5 DJ=5 D8=5 D7=5 C9=6",
 "H7=5",
 "HK=5 HJ=5 HT=5",
 "ST=5 S9=5 S7=5 DQ=5 DJ=5 D8=5 D7=5 C9=6"};
 unsigned comparisons=0;Position p=root(),critical;int taken=0,criticalTaken=0;
 auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;};
 auto show=[&](const std::string& label,int value,const std::string& e){std::cout<<label<<" seat="<<p.next()+1<<" already="<<taken<<" value="<<value;comparisons+=compare(p,taken,value,e.c_str());};
 auto completion=[&](const char* line,int value){for(int c:seq(line)){step(c);check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"witness value");}check(!legal(p)&&taken==value,"terminal witness");};
 for(unsigned i=0;i<=printed.size();i++){
    show("historical prefix="+std::to_string(i),i<15?5:6,hist[i]);
    if(i==14){critical=p;criticalTaken=taken;check(p.next()==0,"critical actor");}
    if(i<printed.size())step(printed[i]);
 }
 completion("CK C9 CA SK SA ST CJ S9 CQ SQ HJ DJ C7 D8 S8",6);
 // Both trump openings, two successive rounds, then a spade lead.
 for(bool low:{true,false}){
    p=root();taken=0;
    auto prefix=seq(low?"H7 H9 HQ HA H8 HT":"H8 H9 HQ HA H7 HT");
    const auto& vectors=low?alt7:alt8;
    for(unsigned i=0;i<prefix.size();i++){step(prefix[i]);show(std::string(low?"H7":"H8")+" plan prefix="+std::to_string(i+1),5,vectors[i]);}
    completion("ST SK SA HK S9 SQ HJ S7 DT DA DQ CT DK DJ C8 CK C9 CA S8 CJ D8 CQ C7 D7",5);
 }
 const std::array<std::pair<const char*,const char*>,3> repairs{{
 {"SK","SA ST SQ HJ S9 CT CK C9 CA S8 CJ DJ CQ C7 D8"},
 {"SQ","SA ST SK HJ S9 CT CK C9 CA S8 CJ DJ CQ C7 D8"},
 {"S8","SA ST SK HJ S9 CT CK C9 CA SQ CJ DJ CQ C7 D8"}
 }};
 for(auto [lead,line]:repairs){p=critical;taken=criticalTaken;step(card(lead));show(std::string("fifth trick repair ")+lead,5,"SA=5 HJ=5 CK=5 CJ=5 C7=5");completion(line,5);}
 check(comparisons==148,"coverage");
 std::cout<<"AK-O-013 verified historical_prefixes=16 candidate_values="<<comparisons<<" historical=6 optimal=5 trump_witnesses=2 repairs=3\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
