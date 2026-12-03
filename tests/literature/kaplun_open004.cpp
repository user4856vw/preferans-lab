#include "engine.hpp"
#include "packed_endgame.hpp"
#include "training.hpp"
#include <iostream>
#include <sstream>
#include <map>
#include <tuple>
#include <bit>
using namespace pref;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
int card(std::string s){check(s.size()==2,"card length");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(8*a+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> out;for(std::string x;in>>x;)out.push_back(card(x));return out;}
Mask hand(const char* s){Mask out=0;for(int x:seq(s)){check(!(out&bit(x)),"duplicate");out|=bit(x);}return out;}
std::string name(int x){return std::string(1,"SHDC"[x/8])+std::string(1,"AKQJT987"[x%8]);}
Position root(){Position p;p.declarer=0;p.trump=3;p.leader=0;
 p.hand={hand("SQ SA C9 CJ CQ CA D7 DJ DK HA"),hand("S8 S9 C8 C7 D8 DT DA H7 H8 H9"),hand("S7 ST SJ SK CK CT D9 DQ HQ HK")};
 Mask all=hand("HJ HT");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Pages 224-225: opening CA printed in auction/lead row; concession after
// two cards of sixth trick. Page 226 subsequently supplied and checked.
const auto printed=seq("CA C7 CT HA H7 HQ C9 C8 CK HK CJ H8 DK DA DQ DT D9");
using Values=std::map<int,int>;
Values parse(const char* str){Values out;std::istringstream s(str);std::string x;while(s>>x){check(x.size()==4&&x[2]=='=',"expected token");check(out.emplace(card(x.substr(0,2)),x[3]-'0').second,"duplicate expected");}return out;}
unsigned compare(const Position& p,int taken,int value,const char* expected){
    check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"position value");
    Values a,b;for(auto m:evaluate(p))a.emplace(m.card,taken+m.tricks);for(auto m:evaluate_uncached(p))b.emplace(m.card,taken+m.tricks);
    check(a==parse(expected)&&a==b&&a.size()==std::popcount(legal(p)),"candidate vector");
    for(auto [x,v]:a)std::cout<<" "<<name(x)<<"="<<v;
    std::cout<<'\n';return a.size();
}
// Within scalar-optimal moves, can declarer guarantee a specified trick
// composition against every scalar-optimal defensive continuation?
// Fixed root and suit ownership; boundary keys include needed suit counts.
using Composition=std::array<int,4>;
using CompositionKey=std::tuple<std::array<Mask,3>,int,Composition>;
bool guarantees(const Position& p,Composition need,std::map<CompositionKey,bool>& memo){
    for(int n:need)if(n<0)return false;
    if(!legal(p))return need==Composition{};
    CompositionKey key{p.hand,p.leader,need};
    if(p.table.empty())if(auto it=memo.find(key);it!=memo.end())return it->second;
    bool maximizing=p.next()==p.declarer,ok=!maximizing;
    int target=optimized(p);
    for(Mask m=legal(p);m;m&=m-1){
        int c=std::countr_zero(m);auto [q,g]=play(p,c);
        if(g+optimized(q)!=target)continue;
        auto left=need;
        if(g){check(q.table.empty()&&q.leader==p.declarer,"winning trick");
            int winnerCard=q.leader==(p.leader+2)%3?c:p.table[(q.leader+3-p.leader)%3];
            --left[winnerCard/8];}
        bool a=guarantees(q,left,memo);
        if(maximizing&&a){ok=true;break;}
        if(!maximizing&&!a){ok=false;break;}
    }
    if(p.table.empty())memo.emplace(key,ok);return ok;
}
int main(){try{
 load_endgames_from_environment();
 const std::array<const char*,18> expected{
 "SA=6 SQ=6 HA=7 DK=6 DJ=6 D7=6 CA=6 CQ=6 CJ=6 C9=6",
 "C8=6 C7=6","CK=7 CT=6",
 "SA=6 SQ=6 HA=6 DK=6 DJ=5 D7=6 CQ=6 CJ=6 C9=6",
 "H9=6 H8=6 H7=6","HK=6 HQ=6",
 "SA=6 SQ=6 DK=6 DJ=5 D7=6 CQ=6 CJ=6 C9=6",
 "C8=6","CK=6","SK=7 SJ=7 ST=7 S7=7 HK=6 DQ=6 D9=6",
 "CQ=6 CJ=6","H9=6 H8=6",
 "SA=5 SQ=5 DK=6 DJ=5 D7=6 CQ=6",
 "DA=6 DT=7 D8=6","DQ=6 D9=7",
 "S9=7 S8=7 H9=7 DT=6 D8=7","D9=6","DJ=6 D7=6"};
 unsigned comparisons=0;Position p=root(),critical;int taken=0;
 auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;};
 for(unsigned i=0;i<=printed.size();i++){
    std::cout<<"prefix="<<i<<" seat="<<p.next()+1<<" already="<<taken;
    comparisons+=compare(p,taken,i?6:7,expected[i]);
    if(i==14)critical=p;
    if(i<printed.size())step(printed[i]);
 }
 for(int c:seq("DJ SA S9 SJ SQ S8 SK ST CQ H9 D7 D8 S7")){
    step(c);check(taken+optimized(p)==6,"losing witness value");
 }
 check(taken==6&&!legal(p),"losing witness terminal");
 p=critical;taken=3;step(card("D9"));
 std::cout<<"historical_low_diamond";comparisons+=compare(p,taken,7,"S9=7 S8=7 H9=7 DT=7 D8=7");
 p=root();taken=0;
 const std::array<const char*,6> extra{"H9=7 H8=7 H7=7","HK=7 HQ=7","SA=6 SQ=6 DK=7 DJ=6 D7=6 CA=6 CQ=6 CJ=6 C9=6","DA=7 DT=7 D8=7","DQ=7 D9=7","S9=8 S8=8 H9=8 H8=8 DT=7 D8=7 C8=7 C7=7"};
 auto alt=seq("HA H7 HQ DK DA DQ");Position altLow;
 for(unsigned i=0;i<alt.size();i++){
    step(alt[i]);std::cout<<"alternative_prefix="<<i+1<<" seat="<<p.next()+1;
    comparisons+=compare(p,taken,7,extra[i]);if(i==4)altLow=p;
 }
 for(int c:seq("DT D9 DJ SA S9 SJ SQ S8 SK ST CQ C8 D7 D8 CK S7 CA C7 CJ H9 CT C9 H8 HK")){
    step(c);check(taken+optimized(p)==7,"winning witness value");
 }
 check(taken==7&&!legal(p),"winning witness terminal");
 p=altLow;taken=1;step(card("D9"));std::cout<<"alternative_low_diamond";comparisons+=compare(p,taken,7,"S9=7 S8=7 H9=7 H8=7 DT=7 D8=7 C8=7 C7=7");
 // Page 226: low diamond after corrected opening. All eight returns
 // have value seven, but a heart return realizes the author's composition.
 Position low=p;int lowTaken=taken;
 for(const char* heart:{"H8","H9"}){
    p=low;taken=lowTaken;step(card(heart));
    std::cout<<"p226_heart="<<heart;comparisons+=compare(p,taken,7,"HK=7");
    std::map<CompositionKey,bool> memo;
    check(guarantees(p,{2,0,0,4},memo),"author composition not guaranteed against scalar-optimal defence");
    step(card("HK"));
    std::cout<<"p226_ruff="<<heart;comparisons+=compare(p,taken,7,"CA=6 CQ=7 CJ=7 C9=7");
 }
 p=low;taken=lowTaken;
 // H8 branch: legal scalar-optimal witness with 2 spades, 1 heart,
 // 0 diamonds, 4 clubs won by declarer. The initial HA was already won.
 Composition composition{0,1,0,0};
 for(int c:seq("H8 HK CQ DJ DT DQ SK SA S9 SQ S8 SJ D7 D8 CK ST CA C8 CJ C7 CT C9 H9 S7")){
    Position before=p;int old=taken;step(c);
    check(taken+optimized(p)==7,"p226 witness value");
    if(taken>old){int winning=p.leader==(before.leader+2)%3?c:before.table[(p.leader+3-before.leader)%3];++composition[winning/8];}
 }
 check(taken==7&&!legal(p)&&composition==Composition{2,1,0,4},"p226 composition");
 std::cout<<"p226 optimal composition 2S/1H/0D/4C confirmed for both heart returns\n";
 check(comparisons==118,"coverage");
 std::cout<<"AK-O-004 verified prefixes=18 alternative_vectors=8 candidate_values="<<comparisons<<" terminal=6/7\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
