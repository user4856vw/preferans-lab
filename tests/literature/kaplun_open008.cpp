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
 p.hand={hand("S8 ST SA C8 CT CQ DT DQ H8 HQ"),hand("C7 CJ CK CA D9 DK H7 H9 HT HK"),hand("S7 SQ SK C9 D7 D8 DJ DA HJ HA")};
 Mask all=hand("SJ S9");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published columns third/first/second. Chronological replay:
// trick six led by third hand S7, first follows SA, second ruffs H9.
const auto printed=seq("DQ D9 D7 DT DK DA SK S8 H7 CA C9 C8 C7 HJ CT S7 SA H9");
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
 // witnesses calculated locally: 5,604,541 calls; 451,598 boundary/threshold entries.
 const std::array<const char*,19> expected{"SA=5 ST=5 S8=5 HQ=5 H8=5 DQ=5 DT=5 CQ=6 CT=6 C8=6",
 "DK=5 D9=5",
 "DA=6 DJ=5 D8=5 D7=5",
 "SA=5 ST=5 S8=5 HQ=5 H8=5 DT=5 CQ=6 CT=6 C8=6",
 "DK=5",
 "DA=5 DJ=7 D8=7",
 "SK=5 SQ=5 S7=5 HA=6 HJ=6 DJ=6 D8=6 C9=6",
 "SA=5 ST=5 S8=5",
 "HK=4 HT=5 H9=5 H7=5",
 "HK=3 HT=4 H9=4 CA=5 CK=5 CJ=4 C7=4",
 "C9=5",
 "CQ=5 CT=5 C8=5",
 "HK=3 HT=4 H9=4 CK=4 CJ=5 C7=5",
 "HA=6 HJ=5",
 "CQ=5 CT=5",
 "SQ=5 S7=5 HA=6 DJ=6 D8=6",
 "SA=5 ST=5",
 "HK=4 HT=5 H9=5",
 "HK=3 HT=5 CK=5 CJ=5"};
 unsigned comparisons=0;Position p=root(),critical,late;int taken=0;
 std::array<int,4> composition{};
 auto step=[&](int c){Position before=p;auto [q,g]=play(p,c);p=q;taken+=g;
    if(g){int x=p.leader==(before.leader+2)%3?c:before.table[(p.leader+3-before.leader)%3];++composition[x/8];}};
 auto show=[&](const char* label,int value,const char* expected){std::cout<<label<<" seat="<<p.next()+1<<" already="<<taken<<" value="<<value;comparisons+=compare(p,taken,value,expected);};
 auto completion=[&](const char* str,int value){for(int x:seq(str)){step(x);check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"witness value");}check(!legal(p)&&taken==value,"terminal witness");};
 for(unsigned i=0;i<=printed.size();i++){
    std::cout<<"prefix="<<i<<" ";show("historical",5,expected[i]);
    if(i==15){critical=p;check(taken==2&&p.next()==2,"critical");}
    if(i==18){late=p;check(taken==3&&p.next()==1&&composition==std::array<int,4>{0,2,0,1},"late");}
    if(i<printed.size())step(printed[i]);
 }
 completion("HT HA HQ SQ ST HK CK DJ CQ CJ D8 H8",5);
 check(composition==std::array<int,4>{0,3,0,2},"small trump composition");
 p=late;taken=3;composition={0,2,0,1};step(card("CK"));show("late club king",5,"HA=5");
 completion("HA CQ SQ ST HT HK DJ HQ CJ D8 H8",5);
 check(composition==std::array<int,4>{0,4,0,1},"club lead composition");
 p=late;taken=3;composition={0,2,0,1};step(card("CJ"));show("late club jack",5,"HA=5");
 completion("HA CQ SQ ST HT HK DJ HQ CK D8 H8",5);
 check(composition==std::array<int,4>{0,4,0,1},"club jack composition");
 p=late;taken=3;composition={0,2,0,1};step(card("HT"));show("late small trump",5,"HA=5");
 p=late;taken=3;composition={0,2,0,1};step(card("HK"));show("late trump king",3,"HA=3");
 p=critical;taken=2;composition={0,1,0,1};step(card("HA"));show("premature ace",6,"HQ=6 H8=6");
 completion("HQ HK SQ SA HT H9 S7 H8 CK DJ CQ CJ D8 ST",6);
 p=critical;taken=2;composition={0,1,0,1};step(card("SQ"));show("equivalent spade queen",5,"SA=5 ST=5");
 completion("SA HT H9 HA HQ S7 ST HK CK DJ CQ CJ D8 H8",5);
 p=root();p.leader=1;taken=0;composition={};show("counterfactual declarer opening",6,"HK=5 HT=5 H9=5 H7=5 DK=5 D9=5 CA=6 CK=6 CJ=4 C7=4");
 check(comparisons==97,"coverage");
 std::cout<<"AK-O-008 verified prefixes=19 candidate_values="<<comparisons<<" historical=5 premature_ace=6 declarer_lead=6 compositions=3H/2C,4H/1C\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
