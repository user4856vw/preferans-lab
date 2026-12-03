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
Position root(){Position p;p.declarer=2;p.trump=0;p.leader=0;
 p.hand={hand("ST SJ SA C7 C9 CJ CA H7 H9 D9"),hand("S9 C8 CQ CK D8 DT DJ DA H8 HT"),hand("S7 S8 SQ SK DQ DK HJ HQ HK HA")};
 Mask all=hand("CT D7");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published columns 1/2/3/dealer. Four complete tricks and two fifth-trick plays.
const auto printed=seq("D9 DA DK D8 DQ ST CJ CQ S7 SK SA S9 C9 CK");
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
 // Independent fixed-deal threshold minimax: 4,166,719 calls,
 // 324,501 memoized trick-boundary/threshold entries.
 const std::array<const char*,15> expected{"SA=7 SJ=7 ST=7 H9=6 H7=6 D9=6 CA=6 CJ=6 C9=6 C7=6",
 "DA=6 DJ=8 DT=8 D8=8",
 "DK=6 DQ=6",
 "S9=7 HT=7 H8=7 DJ=7 DT=7 D8=7 CK=6 CQ=6 C8=6",
 "DQ=7",
 "SA=8 SJ=7 ST=7",
 "SA=7 SJ=7 H9=7 H7=7 CA=7 CJ=7 C9=7 C7=7",
 "CK=7 CQ=7 C8=7",
 "SK=6 SQ=6 S8=7 S7=7",
 "SK=7 SQ=7 S8=6 HA=7 HK=7 HQ=7 HJ=7",
 "SA=7 SJ=7",
 "S9=7",
 "SJ=7 H9=7 H7=7 CA=7 C9=7 C7=7",
 "CK=7 C8=7",
 "SQ=6 S8=7"};
 unsigned comparisons=0;Position p=root(),critical;int taken=0;
 std::array<int,4> composition{};
 auto step=[&](int c){Position before=p;auto [q,g]=play(p,c);p=q;taken+=g;
    if(g){int x=p.leader==(before.leader+2)%3?c:before.table[(p.leader+3-before.leader)%3];++composition[x/8];}};
 auto show=[&](const std::string& label,int value,const char* e){std::cout<<label<<" seat="<<p.next()+1<<" already="<<taken<<" value="<<value;comparisons+=compare(p,taken,value,e);};
 auto completion=[&](const char* line,int value){for(int c:seq(line)){step(c);check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"witness value");}check(!legal(p)&&taken==value,"terminal witness");};
 for(unsigned i=0;i<=printed.size();i++){
    show("historical prefix="+std::to_string(i),i<=3?6:7,expected[i]);
    if(i==3)critical=p;
    if(i<printed.size())step(printed[i]);
 }
 completion("S8 SQ SJ HT HA H9 H8 HK H7 DJ HQ CA DT HJ C7 C8",7);
 check(composition==std::array<int,4>{3,4,0,0},"historical composition");
 const std::array<std::pair<const char*,const char*>,4> opens{{{"C7","CK SK HA H9 HT HK H7 H8 HQ SJ S9 SA DJ S8 D9 DA DK DT DQ ST CA CQ SQ S7 CJ D8 HJ C9 C8"},
{"C9","CK SK HA H9 HT HK H7 H8 HQ SJ S9 SA DJ S8 D9 DA DK DT DQ ST CA CQ SQ S7 CJ D8 HJ C7 C8"},
{"CJ","CK SK HA H9 HT HK H7 H8 HQ SJ S9 SA DJ S8 D9 DA DK DT DQ ST CA CQ SQ S7 C9 D8 HJ C7 C8"},
{"CA","CK SK HA H9 HT HK H7 H8 HQ SJ S9 SA DJ S8 D9 DA DK DT DQ ST CJ CQ SQ S7 C9 D8 HJ C7 C8"}}};
 for(auto [lead,line]:opens){p=root();taken=0;composition={};step(card(lead));show(std::string("club opening ")+lead,6,"CK=6 CQ=6 C8=6");completion(line,6);}
 const std::array<std::pair<const char*,const char*>,3> repairs{{{"CK","SK CA HA H9 HT HK H7 H8 HQ SJ S9 CJ CQ SQ HJ SA DJ ST DT S8 C9 C8 S7 DQ C7 D8"},
{"CQ","SK CA HA H9 HT HK H7 H8 HQ SJ S9 CJ CK SQ HJ SA DJ ST DT S8 C9 C8 S7 DQ C7 D8"},
{"C8","SK CA HA H9 HT HK H7 H8 HQ SJ S9 CJ CK SQ HJ SA DJ ST DT S8 C9 CQ S7 DQ C7 D8"}}};
 for(auto [lead,line]:repairs){p=critical;taken=0;composition={};step(card(lead));show(std::string("second trick repair ")+lead,6,"SK=6 SQ=6 S8=6 S7=6");completion(line,6);}
 check(comparisons==88,"coverage");
 std::cout<<"AK-O-010 verified historical_prefixes=15 candidate_values="<<comparisons<<" historical=7 optimal=6 repair=6 composition=3S/4H\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
