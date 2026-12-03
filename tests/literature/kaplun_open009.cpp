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
Position root(std::string heart=""){Position p;p.declarer=1;p.trump=0;p.leader=0;
 p.hand={hand("SK SA C8 C9 CT CQ D8 DA H9 HA"),hand("S7 S8 SJ SQ D9 DJ DQ DK HJ HQ"),hand("S9 ST C7 CK CA D7 DT H7 H8 HK")};
 Mask dead=hand("CJ HT");
 if(!heart.empty()){
    p.hand[1]=hand("S7 S8 SJ SQ D9 DJ DQ DK CJ")|bit(card(heart));
    dead=hand("HQ HJ HT")&~bit(card(heart));
 }
 Mask all=dead;check(std::popcount(dead)==2,"discard count");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published columns third/first/second. First four complete tricks,
// fifth lead C8; concession follows, not a fully recorded fifth trick.
const auto printed=seq("HA HJ H7 H9 HQ HK H8 SK S7 SA S8 S9 C8");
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
 // Frozen vectors from separate local threshold minimax, all actual
 // and counterfactual roots evaluated. Actual 2,488,475 calls/210,108
 // boundary-threshold entries; each singleton-heart world 1,849,960/137,091.
 const std::array<const char*,14> expected{"SA=3 SK=3 HA=3 H9=5 DA=5 D8=5 CQ=3 CT=3 C9=3 C8=3",
 "HQ=3 HJ=3",
 "HK=6 H8=3 H7=3",
 "SA=3 SK=3 H9=3 DA=5 D8=5 CQ=3 CT=3 C9=3 C8=3",
 "HQ=3",
 "HK=3 H8=6",
 "ST=5 S9=5 H8=3 DT=5 D7=5 CA=5 CK=5 C7=5",
 "SA=3 SK=3",
 "SQ=3 SJ=3 S8=3 S7=3",
 "SA=3 DA=5 D8=5 CQ=3 CT=3 C9=3 C8=3",
 "SQ=3 SJ=3 S8=3",
 "ST=3 S9=3",
 "DA=5 D8=5 CQ=3 CT=3 C9=3 C8=3",
 "SQ=3 SJ=3"};
 const std::array<const char*,14> alternate{"SA=3 SK=3 HA=3 H9=3 DA=5 D8=5 CQ=5 CT=5 C9=5 C8=5",
 "HEART=3",
 "HK=3 H8=3 H7=3",
 "SA=3 SK=3 H9=3 DA=5 D8=5 CQ=5 CT=5 C9=5 C8=5",
 "SQ=3 SJ=3 S8=3 S7=3",
 "HK=3 H8=3",
 "SQ=2 SJ=2 S8=2 DK=3 DQ=3 DJ=3 D9=2 CJ=3",
 "DT=3 D7=3",
 "DA=3 D8=3",
 "SA=3 SK=3 D8=5 CQ=3 CT=3 C9=3 C8=3",
 "CJ=3",
 "CA=3 CK=3 C7=6",
 "ST=5 S9=5 H8=3 D7=5 CK=5 C7=5",
 "SA=3 SK=3"};
 unsigned comparisons=0;Position p=root();int taken=0;
 std::array<int,3> winners{};
 auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;if(p.table.empty())++winners[p.leader];};
 auto show=[&](const std::string& label,int value,const char* e){std::cout<<label<<" seat="<<p.next()+1<<" already="<<taken<<" value="<<value;comparisons+=compare(p,taken,value,e);};
 auto completion=[&](const std::string& line,int value){for(int c:seq(line.c_str())){step(c);check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"witness value");}check(!legal(p)&&taken==value,"terminal witness");};
 for(unsigned i=0;i<=printed.size();i++){show("historical prefix="+std::to_string(i),3,expected[i]);if(i<printed.size())step(printed[i]);}
 completion("SQ CA DK DT DA CQ SJ CK DQ D7 D8 DJ ST CT C7 C9 D9",3);
 p=root();p.leader=1;taken=0;winners={};show("declarer opening",5,"SQ=3 SJ=3 S8=3 S7=3 HQ=3 HJ=3 DK=5 DQ=5 DJ=5 D9=2");
 completion("DK DT DA SA SQ ST SK SJ S9 HA HQ H8 H9 HJ HK H7 D8 S8 S7 D7 CQ DQ CA CT DJ CK C9 D9 C7 C8",5);
 // Keep both defenders fixed. The 12 other cards have precisely three
 // possible ten-card holdings with exactly one heart; all nonhearts retained.
 for(std::string heart:{"HQ","HJ","HT"}){
    p=root(heart);taken=0;winners={};
    auto line=seq(("HA "+heart+" H7 H9 S7 HK DK DT DA C8 CJ CA H8").c_str());
    for(unsigned i=0;i<=line.size();i++){
        std::string e=i==1?heart+"=3":alternate[i];
        show("singleton "+heart+" prefix="+std::to_string(i),3,e.c_str());
        if(i<line.size())step(line[i]);
    }
    completion("SA SQ SK SJ ST CQ S8 CK DQ D7 D8 DJ S9 CT C7 C9 D9",3);
 }
 check(comparisons==251,"coverage");
 std::cout<<"AK-O-009 verified historical_prefixes=14 singleton_worlds=3 candidate_values="<<comparisons<<" actual=3 declarer_lead=5 singleton=3\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
