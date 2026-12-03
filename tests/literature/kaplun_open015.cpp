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
 p.hand={hand("SJ SK C8 CQ CA D8 DQ H8 HQ HA"),hand("S7 S8 S9 SQ D9 DK H7 H9 HT HK"),hand("SA C7 C9 CT CJ CK D7 DT DJ DA")};
 Mask all=hand("ST HJ");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published columns 2/3/1. First trick is split by a rejected claim.
// All ten tricks recorded, chronological order reconstructed from winners.
const auto printed=seq("HA H9 C7 CJ CQ S7 HQ HT C9 CT CA S8 H8 HK CK DA D8 D9 DJ DQ DK S9 SA SK D7 C8 H7 SJ SQ DT");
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
 // Independent fixed-deal threshold minimax executed locally:
 // historical 7,556,350 calls / 624,026 cached boundary-threshold entries;
 // targeted fourth-trick branches 26,131 calls / 3,381 entries.
 const std::vector<std::string> hist{"SK=6 SJ=6 HA=6 HQ=6 H8=6 DQ=6 D8=6 CA=7 CQ=8 C8=7",
 "HK=6 HT=6 H9=6 H7=6",
 "CK=6 CJ=6 CT=6 C9=6 C7=6",
 "SA=6 DA=6 DJ=6 DT=6 D7=6 CK=6 CJ=6 CT=6 C9=6",
 "CA=7 CQ=6 C8=7",
 "SQ=6 S9=6 S8=6 S7=6 HK=6 HT=6 H7=6 DK=6 D9=6",
 "SK=6 SJ=6 HQ=6 H8=6 DQ=6 D8=6 CA=6 C8=7",
 "HK=6 HT=6 H7=6",
 "CK=6 CT=6 C9=6",
 "SA=5 DA=6 DJ=6 DT=6 D7=6 CK=5 CT=5",
 "CA=5 C8=5",
 "SQ=5 S9=5 S8=5 HK=5 H7=5 DK=5 D9=5",
 "SK=5 SJ=5 H8=5 DQ=6 D8=6 C8=5",
 "HK=5 H7=5",
 "CK=5",
 "SA=5 DA=5 DJ=5 DT=5 D7=5",
 "DQ=5 D8=5",
 "DK=5 D9=5",
 "SA=5 DJ=5 DT=5 D7=5",
 "DQ=5",
 "DK=5",
 "SQ=5 S9=5 H7=6",
 "SA=5",
 "SK=5 SJ=5",
 "DT=5 D7=5",
 "C8=5",
 "SQ=5 H7=5",
 "SJ=5",
 "SQ=5",
 "DT=5"};
 unsigned comparisons=0;Position p=root(),critical;int taken=0,criticalTaken=0;
 std::array<int,3> winners{};
 auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;if(p.table.empty())++winners[p.leader];};
 auto show=[&](const std::string& label,int value,const char* e){std::cout<<label<<" seat="<<p.next()+1<<" already="<<taken<<" value="<<value;comparisons+=compare(p,taken,value,e);};
 auto completion=[&](const char* line,int value){for(int c:seq(line)){step(c);check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"witness value");}check(!legal(p)&&taken==value,"terminal witness");};
 check(hist.size()==printed.size()&&printed.size()==30,"published coverage");
 for(unsigned i=0;i<printed.size();i++){
    show("historical prefix="+std::to_string(i),i<=9?6:5,hist[i].c_str());
    if(i==9){critical=p;criticalTaken=taken;check(p.next()==2&&taken==2,"critical actor");}
    step(printed[i]);
 }
 check(!legal(p)&&taken==5&&winners==std::array<int,3>{3,2,5},"historical terminal");
 struct Alt{const char* lead;int value;const char* values;const char* line;};
 const std::array<Alt,7> alternatives{{{"SA",5,"SK=5 SJ=5","SK SQ DA DQ D9 DJ D8 DK S9 CK SJ DT C8 S8 CA HK CT H8 H7 D7"},
{"DA",6,"DQ=6 D8=6","DQ D9 DJ D8 DK SQ SA SK DT C8 S9 SJ S8 CK D7 CA HK H8 H7 CT"},
{"DJ",6,"DQ=6 D8=6","DQ DK SQ SA SK DA D8 D9 DT C8 S9 SJ S8 CK D7 CA HK H8 H7 CT"},
{"DT",6,"DQ=6 D8=6","DQ DK SQ SA SK DA D8 D9 DJ C8 S9 SJ S8 CK D7 CA HK H8 H7 CT"},
{"D7",6,"DQ=6 D8=6","DQ DK SQ SA SK DA D8 D9 DJ C8 S9 SJ S8 CK DT CA HK H8 H7 CT"},
{"CK",5,"CA=5 C8=5","CA SQ SK S9 SA DA DQ D9 DJ D8 DK S8 CT SJ DT C8 HK H8 H7 D7"},
{"CT",5,"CA=5 C8=5","CA SQ SK S9 SA DA DQ D9 DJ D8 DK S8 CK SJ DT C8 HK H8 H7 D7"}}};
 for(auto a:alternatives){p=critical;taken=criticalTaken;winners={};step(card(a.lead));show(std::string("fourth trick alternative ")+a.lead,a.value,a.values);completion(a.line,a.value);}
 check(comparisons==122,"coverage");
 std::cout<<"AK-O-015 verified historical_prefixes=31 recorded_cards=30 candidate_values="<<comparisons<<" historical=5 optimal=6 diamond_repairs=4 inferior_leads=3\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
