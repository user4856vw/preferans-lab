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
Position root(bool alt=false){Position p;p.declarer=2;p.trump=no_trump;p.misere=true;p.leader=0;
 p.hand={hand("CJ CQ CK CA D8 D9 DT DA H8 HJ"),hand("SJ SQ SK SA C7 C8 CT DQ HT HK"),hand(alt?"S7 S8 S9 ST DJ D7 H7 H9 HQ HA":"S7 S8 S9 ST C9 D7 H7 H9 HQ HA")};
 Mask all=hand(alt?"DK C9":"DK DJ");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published trick contains only HJ HK, then the declarer concedes one.
// HA interception and C9 exit described in the text, not additional recorded plays.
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
 // Independent fixed-deal threshold minimax, memoized at trick boundaries:
 // actual 34,357,359 calls / 1,443,883 states; alternative 29,569,555 / 1,328,164.
 const std::array<const char*,5> historical{"CJ=0 CQ=0 CK=0 CA=0 D8=2 D9=2 DT=2 DA=1 H8=1 HJ=1",
 "HT=1 HK=1",
 "H7=3 H9=3 HQ=3 HA=1",
 "S7=4 S8=4 S9=4 ST=4 C9=1 D7=4 H7=4 H9=4 HQ=2",
 "CJ=1 CQ=1 CK=1 CA=1"};
 const std::array<const char*,15> diamond{"DQ=2",
 "D7=2",
 "SJ=2 SQ=2 SK=2 SA=2 C7=0 C8=0 CT=0 HT=1 HK=1",
 "S7=2 S8=2 S9=2 ST=2",
 "CJ=2 CQ=2 CK=2 CA=2 D9=0 DT=0 DA=0 H8=1 HJ=1",
 "SJ=2 SQ=2 SK=2 C7=0 C8=0 CT=0 HT=1 HK=1",
 "S8=2 S9=2 ST=2",
 "CQ=2 CK=2 CA=2 D9=0 DT=0 DA=0 H8=1 HJ=1",
 "SJ=2 SQ=2 C7=0 C8=0 CT=0 HT=1 HK=1",
 "S9=2 ST=2",
 "CK=2 CA=2 D9=0 DT=0 DA=0 H8=1 HJ=1",
 "SJ=2 C7=0 C8=0 CT=0 HT=1 HK=1",
 "ST=2",
 "CA=2 D9=0 DT=0 DA=0 H8=1 HJ=1",
 "C7=1 C8=1 CT=0 HT=2 HK=2"};
 const std::array<const char*,7> alternative{"CJ=0 CQ=0 CK=0 CA=0 D8=0 D9=0 DT=0 DA=0 H8=0 HJ=0",
 "DQ=0",
 "DJ=0 D7=2",
 "SJ=0 SQ=0 SK=0 SA=0 C7=0 C8=0 CT=0 HT=0 HK=0",
 "SJ=2 SQ=2 SK=2 SA=2 C7=0 C8=0 CT=0 HT=1 HK=2",
 "HT=0 HK=0",
 "H7=3 H9=0 HQ=0 HA=1"};
 unsigned comparisons=0;Position p=root();int taken=0;
 auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;};
 auto show=[&](const char* label,int value,const char* expected){std::cout<<label<<" seat="<<p.next()+1<<" already="<<taken<<" value="<<value;comparisons+=compare(p,taken,value,expected);};
 auto completion=[&](const char* text,int value){for(int x:seq(text)){step(x);check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"witness value");}check(!legal(p)&&taken==value,"terminal witness");};
 auto a=seq("HJ HK HA C9");
 for(unsigned i=0;i<historical.size();i++){show("historical",i?1:2,historical[i]);if(i<a.size())step(a[i]);}
 completion("CJ C7 CQ C8 S7 CK CT S8 CA SJ S9 D8 DQ D7 SQ ST D9 SK H7 DT SA HQ DA HT H9 H8",1);
 p=root();taken=0;
 auto line=seq("D8 DQ D7 SA S7 CJ SK S8 CQ SQ S9 CK SJ ST CA");
 for(unsigned i=0;i<line.size();i++){step(line[i]);show("diamond plan",2,diamond[i]);}
 completion("HT HQ H8 C9 D9 C7 H7 HJ HK C8 H9 DT CT HA DA",2);
 p=root(true);taken=0;show("retained DJ root",0,alternative[0]);
 step(card("D8"));show("retained DJ diamond",0,alternative[1]);
 step(card("DQ"));show("retained DJ response",0,alternative[2]);
 Position choice=p;step(card("DJ"));show("retained DJ safe response",0,alternative[3]);
 p=choice;taken=0;step(card("D7"));show("retained DJ mistaken response",2,alternative[4]);
 p=root(true);taken=0;step(card("HJ"));show("retained DJ heart",0,alternative[5]);
 step(card("HK"));show("retained DJ interception",0,alternative[6]);
 check(comparisons==143,"coverage");
 std::cout<<"AK-O-007 verified candidate_values="<<comparisons<<" actual=2 historical=1 alternative=0\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
