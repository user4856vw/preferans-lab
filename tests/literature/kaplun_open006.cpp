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
 p.hand={hand("S8 ST CQ D7 DT DK DA HJ HQ HA"),hand("SK SA C7 C8 C9 H7 H8 H9 HT HK"),hand("S7 S9 SJ SQ CT CJ CK CA D9 DQ")};
 Mask all=hand("DJ D8");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published columns third/first/second. One full trick and two plays of
// the second. CQ is forced but absent in the printed record.
const auto printed=seq("DA H7 DQ C8 CT");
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
 // Independent fixed-deal minimax: 265,147,996 recursive calls,
 // 5,871,600 cached trick-boundary states in main reference run.
 const std::array<const char*,7> expected{"ST=6 S8=6 HA=5 HQ=5 HJ=5 DA=6 DK=6 DT=6 D7=6 CQ=6",
 "HK=4 HT=6 H9=6 H8=6 H7=6",
 "DQ=6 D9=6",
 "SA=6 SK=6 HK=4 HT=5 H9=5 H8=5 C9=6 C8=6 C7=6",
 "CA=6 CK=6 CJ=6 CT=6",
 "CQ=6",
 "ST=6 S8=6 HA=6 HQ=6 HJ=6 DK=6 DT=6 D7=6"};
 const std::array<const char*,6> extra{"HK=4 HT=5 H9=5 H8=5 H7=5",
 "SQ=5 SJ=5 S9=5 S7=5 DQ=5 D9=5 CA=5 CK=5 CJ=5 CT=5",
 "ST=6 S8=6 HQ=5 HJ=5 DA=6 DK=6 DT=6 D7=6 CQ=6",
 "HK=5 HT=5 H9=5 H8=5",
 "SQ=5 SJ=5 S9=5 DQ=5 D9=5 CA=5 CK=5 CJ=5 CT=5",
 "SA=5 SK=5 HT=5 H9=5 H8=5 C9=5 C8=5 C7=5"};
 unsigned comparisons=0;auto p=root();int taken=0;
 std::array<std::array<int,4>,3> composition{};
 auto step=[&](int c){Position before=p;auto [q,g]=play(p,c);p=q;taken+=g;
    if(p.table.empty()){int w=p.leader;int x=w==(before.leader+2)%3?c:before.table[(w+3-before.leader)%3];++composition[w][x/8];}};
 for(unsigned i=0;i<=printed.size();i++){
    std::cout<<"prefix="<<i<<" seat="<<p.next()+1<<" already="<<taken;
    comparisons+=compare(p,taken,i?6:5,expected[i]);
    if(i<printed.size())step(printed[i]);
 }
 step(card("CQ"));std::cout<<"forced completion of trick two";comparisons+=compare(p,taken,6,expected[6]);
 for(int x:seq("ST SA SQ SK SJ S8 C9 CA HQ HA HT S9 HJ HK S7 H9 D9 DK H8 CK DT C7 CJ D7")){
    step(x);check(taken+optimized(p)==6,"historical witness value");
 }
 check(taken==6&&!legal(p)&&composition[1]==std::array<int,4>{2,4,0,0},"historical terminal composition");
 // Both non-ace trump openings are equally good, all five declarer
 // responses maintain the value five.
 for(int x:seq("HQ HJ")){
    p=root();taken=0;composition={};step(x);
    std::cout<<"alternative opening "<<name(x);
    comparisons+=compare(p,taken,5,"HK=5 HT=5 H9=5 H8=5 H7=5");
 }
 for(int second:seq("HQ HJ")){
    p=root();taken=0;composition={};
    std::vector<int> plan=seq("HA H7 S7");plan.push_back(second);
    for(int x:seq("HK S9 SA SQ ST SK SJ S8 HT DQ"))plan.push_back(x);
    plan.push_back(second==card("HQ")?card("HJ"):card("HQ"));
    for(int x:seq("DA H9 D9 H8 CA DK C9 CK CQ CJ DT C8 CT D7 C7"))plan.push_back(x);
    check(plan.size()==30,"plan length");
    for(unsigned i=0;i<plan.size();i++){
        step(plan[i]);check(taken+optimized(p)==5&&taken+optimized_uncached(p)==5,"alternative witness value");
        if(i<6&&(second==card("HQ")||i>=3)){
            std::cout<<"alternative "<<name(second)<<" prefix="<<i+1<<" seat="<<p.next()+1;
            comparisons+=compare(p,taken,5,extra[i]);
        }
    }
    check(taken==5&&!legal(p),"alternative terminal");
    check(composition[1]==std::array<int,4>{2,3,0,0},"declarer composition");
    check(composition[0][1]+composition[2][1]==2&&composition[0][3]+composition[2][3]==3,"defender composition");
 }
 check(comparisons==115,"coverage");
 std::cout<<"AK-O-006 verified prefixes=6 forced_next=1 alternative_vectors=11 candidate_values="<<comparisons<<" terminal=6/5 defender_composition=2H/3C\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
