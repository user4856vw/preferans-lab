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
Position root(){Position p;p.declarer=2;p.trump=2;p.leader=0;
 p.hand={hand("S7 ST SK C7 CJ D8 DT DA H8 H9"),hand("S8 S9 SJ C8 CT CQ D9 HJ HQ HK"),hand("SQ SA C9 CK CA D7 DJ DQ DK HA")};
 Mask all=hand("HT H7");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Source header says 7 spades; declaration, diagram and legal play establish
// 7 diamonds. Columns 3/1/2. Fifth trick is only partially recorded.
const auto printed=seq("H8 HJ HA CA C7 C8 CK CJ CT DJ DA D9 H9 HQ");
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
 // Independent fixed-deal threshold minimax, mandatory follow suit/trump:
 // historical run 1,638,567 calls / 149,078 boundary-threshold entries.
 const std::vector<std::string> hist{"SK=8 ST=8 S7=8 H9=7 H8=7 DA=7 DT=7 D8=7 CJ=7 C7=7",
 "HK=7 HQ=7 HJ=7",
 "HA=7",
 "SA=7 SQ=7 DK=7 DQ=7 DJ=7 D7=6 CA=7 CK=7 C9=7",
 "CJ=7 C7=7",
 "CQ=7 CT=7 C8=7",
 "SA=7 SQ=7 DK=7 DQ=7 DJ=7 D7=6 CK=7 C9=6",
 "CJ=7",
 "CQ=7 CT=7",
 "SA=7 SQ=7 DK=7 DQ=7 DJ=7 D7=6 C9=7",
 "DA=7 DT=7 D8=7",
 "D9=7",
 "SK=8 ST=8 S7=8 H9=8 DT=7 D8=7",
 "HK=8 HQ=8",
 "DK=8 DQ=8 D7=8"};
 const std::vector<std::string> club7{"CQ=7 CT=7 C8=8",
 "CA=7 CK=7 C9=7",
 "SA=7 SQ=7 HA=7 DK=7 DQ=7 DJ=7 D7=6 CK=7 C9=6",
 "DA=7 DT=7 D8=7",
 "D9=7",
 "SK=8 ST=8 S7=8 H9=7 H8=7 DT=7 D8=7 CJ=7",
 "CQ=8 C8=7",
 "CK=7 C9=7",
 "SA=7 SQ=7 HA=7 DK=7 DQ=7 D7=6 C9=7",
 "DT=7 D8=7",
 "SJ=7 S9=7 S8=7 HK=7 HQ=7 HJ=7 CQ=8",
 "SA=7 SQ=7 HA=7 DK=7 D7=6 C9=7",
 "D8=7",
 "SJ=7 S9=7 HK=7 HQ=7 HJ=7 CQ=8",
 "SA=7 SQ=7 HA=7 D7=7 C9=7"};
 const std::vector<std::string> clubJ{"CQ=7 CT=7 C8=7",
 "CA=7 CK=7 C9=7",
 "SA=7 SQ=7 HA=7 DK=7 DQ=7 DJ=7 D7=6 CK=7 C9=6",
 "DA=7 DT=7 D8=7",
 "D9=7",
 "SK=8 ST=8 S7=8 H9=7 H8=7 DT=7 D8=7 C7=7",
 "CQ=7 CT=7",
 "CK=7 C9=6",
 "SA=7 SQ=7 HA=7 DK=7 DQ=7 D7=6 C9=7",
 "DT=7 D8=7",
 "SJ=7 S9=7 S8=7 HK=7 HQ=7 HJ=7 CQ=8",
 "SA=7 SQ=7 HA=7 DK=7 D7=6 C9=7",
 "D8=7",
 "SJ=7 S9=7 HK=7 HQ=7 HJ=7 CQ=8",
 "SA=7 SQ=7 HA=7 D7=7 C9=7"};
 const std::vector<std::string> repair{"SJ=7 S9=7 S8=7 HK=7 HQ=7 CQ=8",
 "DK=7 DQ=7 D7=6",
 "SA=7 SQ=7 DQ=7 D7=6 C9=7"};
 unsigned comparisons=0;Position p=root(),critical;int taken=0;
 std::array<int,4> composition{};
 auto step=[&](int c){Position before=p;auto [q,g]=play(p,c);p=q;taken+=g;
    if(g){int x=p.leader==(before.leader+2)%3?c:before.table[(p.leader+3-before.leader)%3];++composition[x/8];}};
 auto show=[&](const std::string& label,int value,const std::string& e){std::cout<<label<<" seat="<<p.next()+1<<" already="<<taken<<" value="<<value;comparisons+=compare(p,taken,value,e.c_str());};
 auto completion=[&](const char* line,int value){for(int c:seq(line)){step(c);check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"witness value");}check(!legal(p)&&taken==value,"terminal witness");};
 for(unsigned i=0;i<=printed.size();i++){
    show("historical prefix="+std::to_string(i),i<=12?7:8,hist[i]);
    if(i==12)critical=p;
    if(i<printed.size())step(printed[i]);
 }
 completion("DK DQ DT SJ C9 D8 CQ SK S9 SA SQ ST S8 D7 S7 HK",8);
 check(composition==std::array<int,4>{2,1,3,2},"historical trick composition");
 for(const auto& lead:{"C7","CJ"}){
    p=root();taken=0;composition={};
    bool low=std::string(lead)=="C7";
    auto prefix=seq(low?"C7 CT CA DJ DA D9 CJ C8 CK DQ DT S8 DK D8 S9":"CJ C8 CA DJ DA D9 C7 CT CK DQ DT S8 DK D8 S9");
    const auto& vectors=low?club7:clubJ;
    check(prefix.size()==vectors.size(),"club prefix coverage");
    for(unsigned i=0;i<prefix.size();i++){step(prefix[i]);show(std::string("club ")+lead+" prefix="+std::to_string(i+1),7,vectors[i]);}
    completion("SA ST SJ SQ SK HK S7 HQ D7 HA H9 HJ C9 H8 CQ",7);
    check(composition==std::array<int,4>{1,1,3,2},"club witness composition");
 }
 for(const auto& lead:{"DT","D8"}){
    p=critical;taken=3;composition={0,1,0,2};
    auto prefix=seq((std::string(lead)+" S8 DK").c_str());
    for(unsigned i=0;i<prefix.size();i++){step(prefix[i]);show(std::string("repair ")+lead+" prefix="+std::to_string(i+1),7,repair[i]);}
    completion(std::string(lead)=="DT"?"SA ST SJ SQ SK S9 S7 HK DQ C9 D8 CQ H9 HQ D7":"SA ST SJ SQ SK S9 S7 HK DQ C9 DT CQ H9 HQ D7",7);
 }
 check(comparisons==219,"coverage");
 std::cout<<"AK-O-012 verified historical_prefixes=15 candidate_values="<<comparisons<<" historical=8 optimal=7 club_witnesses=2 repairs=2 composition=2S/1H/3D/2C\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
