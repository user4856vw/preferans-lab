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
Position root(){Position p;p.declarer=1;p.trump=2;p.leader=0;
 p.hand={hand("S8 S9 ST C9 CJ CK H7 H8 HK HA"),hand("SA SJ SQ CT D7 D9 DT DJ DQ DK"),hand("S7 SK C7 C8 CQ CA D8 DA H9 HQ")};
 Mask all=hand("HJ HT");for(auto h:p.hand){check(std::popcount(h)==10&&!(all&h),"deck");all|=h;}check(all==~Mask(0),"coverage");validate(p);return p;
}
// Published columns 1/2/3: first trick and second lead, concession seven.
const auto printed=seq("S8 SA S7 CT");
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
 // Independent fixed-deal threshold minimax: 3,366,577 calls / 250,007
 // cached boundary-threshold entries; targeted transfer analysis separately
 // 97,378 calls / 6,887 entries. No production solver in reference runs.
 const std::vector<std::string> hist{"ST=7 S9=7 S8=7 HA=7 HK=7 H8=7 H7=7 CK=7 CJ=7 C9=7",
 "SA=7 SQ=6 SJ=6",
 "SK=8 S7=7",
 "SQ=6 SJ=6 DK=6 DQ=6 DJ=6 DT=6 D9=6 D7=6 CT=7",
 "CA=7 CQ=7 C8=7 C7=7"};
 unsigned comparisons=0;Position p=root(),critical;int taken=0,criticalTaken=0;
 auto step=[&](int c){auto [q,g]=play(p,c);p=q;taken+=g;};
 auto show=[&](const std::string& label,int value,const char* e){std::cout<<label<<" seat="<<p.next()+1<<" already="<<taken<<" value="<<value;comparisons+=compare(p,taken,value,e);};
 auto completion=[&](const char* line,int value){for(int c:seq(line)){step(c);check(taken+optimized(p)==value&&taken+optimized_uncached(p)==value,"witness value");}check(!legal(p)&&taken==value,"terminal witness");};
 for(unsigned i=0;i<=printed.size();i++){
    show("historical prefix="+std::to_string(i),7,hist[i].c_str());
    if(i==3){critical=p;criticalTaken=taken;}
    if(i<printed.size())step(printed[i]);
 }
 completion("CA CK SK ST SQ HQ HA DK DQ DA S9 H9 HK DJ DT D8 H8 SJ CQ H7 D9 C8 CJ D7 C7 C9",7);
 struct Alt{const char* lead;const char* values;const char* line;};
 const std::array<Alt,8> alternatives{{{"SQ","SK=6","SK ST HQ HA DK SJ D8 S9 H9 HK DQ DJ DA H8 CA CK CT CQ CJ DT D9 C8 H7 D7 C7 C9"},
{"SJ","SK=6","SK ST HQ HA DK SQ D8 S9 H9 HK DQ DJ DA H8 CA CK CT CQ CJ DT D9 C8 H7 D7 C7 C9"},
{"DK","DA=6 D8=7","DA HA SK ST SQ CQ CK CT S9 SJ D8 HQ HK DQ DJ H9 H8 DT CA H7 D9 C8 CJ D7 C7 C9"},
{"DQ","DA=6 D8=7","DA HA SK ST SQ CQ CK CT S9 SJ D8 HQ HK DK DJ H9 H8 DT CA H7 D9 C8 CJ D7 C7 C9"},
{"DJ","DA=6 D8=7","DA HA SK ST SQ CQ CK CT S9 SJ D8 HQ HK DK DQ H9 H8 DT CA H7 D9 C8 CJ D7 C7 C9"},
{"DT","DA=6 D8=7","DA HA SK ST SQ CQ CK CT S9 SJ D8 HQ HK DK DQ H9 H8 DJ CA H7 D9 C8 CJ D7 C7 C9"},
{"D9","DA=6 D8=7","DA HA SK ST SQ CQ CK CT S9 SJ D8 HQ HK DK DQ H9 H8 DJ CA H7 DT C8 CJ D7 C7 C9"},
{"D7","DA=6 D8=6","DA HA SK ST SQ CQ CK CT S9 SJ D8 HQ HK DK DQ H9 H8 DJ CA H7 DT C8 CJ D9 C7 C9"}}};
 for(auto a:alternatives){p=critical;taken=criticalTaken;step(card(a.lead));show(std::string("alternative ")+a.lead,6,a.values);completion(a.line,6);}
 struct Deep{const char* prefix;int value;const char* values;};
 const std::array<Deep,5> transfers{{{"S8 SA S7 DK DA HA SK ST SQ",6,"HQ=7 H9=7 D8=7 CA=7 CQ=6 C8=6 C7=6"},
{"S8 SA S7 DK DA HA SK ST SQ CQ",6,"CK=6 CJ=7 C9=7"},
{"S8 SA S7 DK DA HA SK ST SQ C7",6,"CK=6 CJ=6 C9=8"},
{"S8 SA S7 CT CA CK SK ST SQ",7,"HQ=7 H9=7 DA=7 D8=7 CQ=7 C8=7 C7=7"},
{"S8 SA S7 CT CA CK SK ST SQ CQ",7,"CJ=7 C9=7"}}};
 for(auto a:transfers){p=root();taken=0;for(int c:seq(a.prefix))step(c);show(std::string("communication ")+a.prefix,a.value,a.values);}
 check(comparisons==64,"coverage");
 std::cout<<"AK-O-014 verified historical_prefixes=5 candidate_values="<<comparisons<<" historical=7 optimal=7 alternative_leads=8 alternative_value=6\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
