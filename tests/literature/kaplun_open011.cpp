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
Position root(bool swap=false,Mask discard=0){
    Position p;p.declarer=1;p.trump=0;p.leader=0;
    p.hand={hand("SA S9 C7 CQ D7 DT DA H8 H9 HK"),hand("S7 S8 SQ SK CT CJ CK CA HT DQ"),hand("ST SJ C8 C9 DJ DK H7 HJ HQ HA")};
    Mask twelve=p.hand[1]|hand("D8 D9");
    if(!discard)discard=hand("D8 D9");
    check(std::popcount(discard)==2&&!(discard&~twelve),"discard");
    p.hand[1]=twelve&~discard;
    if(swap){Mask a=p.hand[0]&255u,b=p.hand[2]&255u;p.hand[0]=(p.hand[0]&~255u)|b;p.hand[2]=(p.hand[2]&~255u)|a;}
    Mask all=discard;for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published record stops after D7 DQ, followed by concession.
// All remaining moves below are explicitly constructed counterfactual witnesses.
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
 // Frozen results from independent threshold-minimax sweep. Discard enumeration
 // order: ascending set-bit index i, then ascending j > i.
 const std::array<std::string,2> expectedDiscard{"133555533443355553344355553344555533446664466664455644554455444445","111533322441153332244354443344544433446664466664455644554455444445"};
 const std::array<std::array<unsigned,11>,2> expectedHistogram{{{0,1,0,13,21,23,8,0,0,0,0},{0,5,4,11,27,11,8,0,0,0,0}}};
 unsigned discardChecks=0,comparisons=0;
 for(unsigned sw=0;sw<2;++sw){
    auto r=root(sw);Mask twelve=r.hand[1]|hand("D8 D9");unsigned n=0;
    std::array<unsigned,11> histogram{};
    for(Mask a=twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        int i=std::countr_zero(a),j=std::countr_zero(b);
        Position p=root(sw,bit(i)|bit(j));
        int v=optimized(p),u=optimized_uncached(p),expected=expectedDiscard[sw].at(n++)-'0';
        if(v!=expected||u!=expected){std::cerr<<"discard mismatch swap="<<sw<<" "<<name(i)<<" "<<name(j)<<" expected="<<expected<<" actual="<<v<<" uncached="<<u<<'\n';throw std::runtime_error("discard sweep");}
        ++histogram.at(v);++discardChecks;
        std::cout<<"discard swap="<<sw<<" "<<name(i)<<" "<<name(j)<<" value="<<v<<'\n';
    }
    check(n==66&&histogram==expectedHistogram[sw],"discard histogram");
 }
 const std::vector<std::string> original{"SA=7 S9=7 HK=6 H9=6 H8=6 DA=6 DT=6 D7=6 CQ=7 C7=7",
"DQ=6",
"DK=6 DJ=8",
"SJ=7 ST=7 HA=6 HQ=6 HJ=6 H7=6 DJ=6 C9=7 C8=7",
"DA=6 DT=6",
"SK=6 SQ=6 S8=6 S7=6",
"SK=6 SQ=6 S8=6 HT=6 CA=6 CK=6 CJ=5 CT=5",
"SJ=6 ST=6",
"SA=6 S9=7",
"S9=7 HK=6 H9=7 H8=7 DT=6 CQ=7 C7=7",
"SQ=6 S8=4",
"ST=6",
"S8=3 HT=3 CA=6 CK=6 CJ=2 CT=2"};
 const std::vector<std::string> exchanged{"SJ=7 ST=7 HK=7 H9=7 H8=7 DA=6 DT=6 D7=6 CQ=7 C7=7",
"DQ=6",
"DK=6 DJ=8",
"SA=7 S9=7 HA=7 HQ=7 HJ=7 H7=7 DJ=6 C9=7 C8=7",
"DA=6 DT=6",
"SK=6 SQ=6 S8=6 S7=6",
"SK=6 SQ=6 S8=4 HT=5 CA=6 CK=6 CJ=4 CT=4",
"SA=6 S9=7",
"SJ=6 ST=6",
"S9=7 HA=7 HQ=6 HJ=6 H7=6 C9=7 C8=7",
"HK=6 H9=8 H8=8",
"HT=6",
"SJ=7 H9=7 H8=7 DT=6 CQ=7 C7=7",
"SQ=6 S8=4",
"S9=6",
"S8=3 CA=6 CK=6 CJ=2 CT=2"};
 for(unsigned sw=0;sw<2;++sw){
    auto p=root(sw);int taken=0;
    auto prefix=seq(sw?"D7 DQ DK DJ DA S7 SK SA ST H7 HK HT DT SQ S9":"D7 DQ DK DJ DA S7 SK SJ SA DT SQ ST");
    const auto& vectors=sw?exchanged:original;
    check(vectors.size()==prefix.size()+1,"prefix coverage");
    auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;};
    for(unsigned i=0;i<vectors.size();++i){
        std::cout<<"plan swap="<<sw<<" prefix="<<i<<" seat="<<p.next()+1<<" already="<<taken;
        comparisons+=compare(p,taken,6,vectors[i].c_str());
        if(i<prefix.size())step(prefix[i]);
    }
    for(int c:seq(sw?"CA C9 CQ CK C8 C7 CJ HA SJ H9 S8 HQ CT HJ H8":"CA C9 CQ CK C8 C7 CJ HA S9 HK HT HQ H9 S8 HJ CT H7 H8")){
        step(c);check(taken+optimized(p)==6&&taken+optimized_uncached(p)==6,"witness value");
    }
    check(!legal(p)&&taken==6,"terminal witness");
 }
 check(discardChecks==132&&comparisons==121,"coverage");
 std::cout<<"AK-O-011 verified historical_prefixes=3 discard_checks="<<discardChecks<<" candidate_values="<<comparisons<<" original=6 exchanged=6 winning_discards=0\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
