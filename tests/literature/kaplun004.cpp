#include "engine.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace pref;
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
int card(std::string s){return int(8*std::string("SHDC").find(s[0])+std::string("AKQJT987").find(s[1]));}
std::string name(int c){return {"SHDC"[c/8],"AKQJT987"[c%8]};}
Mask hand(const char* s){std::istringstream in(s);Mask h=0;for(std::string c;in>>c;){auto b=bit(card(c));check(!(h&b),"duplicate");h|=b;}return h;}
Position root(bool counter=false){
    Position p;p.trump=3;p.declarer=1;p.leader=0;
    p.hand={hand("SJ S9 S8 HA HJ DK DJ DT D9 C8"),
            hand(counter?"S7 HK H8 H7 DA D7 CA CK CQ C7":"SA SK DA DQ D8 D7 CA CJ CT C9"),
            hand(counter?"SA SK SQ HT H9 DQ D8 CJ CT C9":"SQ S7 HK HT H9 H8 H7 CK CQ C7")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("ST HQ"),"discard");return p;
}
int move_value(const Position& p,const char* c){
    auto a=evaluate(p),b=evaluate_uncached(p);check(a.size()==b.size(),"move count");
    for(unsigned i=0;i<a.size();++i)check(a[i].card==b[i].card&&a[i].tricks==b[i].tricks,"differential");
    for(auto m:a)if(m.card==card(c))return m.tricks;
    throw std::runtime_error("illegal candidate");
}
int step(Position& p,const char* c){auto [q,g]=play(p,card(c));p=q;return g;}
int main(int argc,char** argv){try{
    load_endgames_from_environment();
    auto p=root();const int expected[]={7,7,7,7,7,8,7,7,7,6};
    auto a=evaluate(p);check(a.size()==10,"legal leads");
    for(unsigned i=0;i<a.size();++i)check(a[i].tricks==expected[i]&&move_value(p,name(a[i].card).c_str())==expected[i],"root value");
    auto q=p;step(q,"S8");step(q,"SA");step(q,"S7");
    check(move_value(q,"DA")==5&&move_value(q,"DQ")==6&&move_value(q,"SK")==6,"second trick");
    q=p;step(q,"C8");step(q,"CA");step(q,"C7");
    check(move_value(q,"DA")==4&&move_value(q,"DQ")==5,"after trump lead");
    auto witness=root(true);check(move_value(witness,"C8")==6&&move_value(witness,"S8")==5,"counterexample");
    const char* history[10][3]={{"S8","SA","S7"},{"D9","DA","C7"},{"HA","C9","HT"},{"DT","D7","CQ"},{"HJ","CT","H9"},{"DJ","D8","CK"},{"C8","CJ","H8"},{"S9","CA","H7"},{"SJ","SK","SQ"},{"DK","DQ","HK"}};
    std::array<int,3> wins{};
    for(auto& row:history){for(int i=0;i<3;++i)step(p,row[p.next()]);++wins[p.leader];}
    check(wins==std::array<int,3>{1,6,3}&&!legal(p),"historical replay");
    std::cout<<"AK-004 replay, every lead, second-trick mistake, counterexample passed\n";
    if(argc==1)return 0;
    InformationSet x;x.trump=3;x.leader=x.observer=0;x.declarer=1;x.remaining={10,10,10};x.own=root().hand[0];x.unseen=~x.own;
    PreparedSampler sampler(x);
    std::cout<<"feasible worlds="<<sampler.world_count()<<"\n";
    std::array<int,11> regret{};std::array<int,3> compare8{};int sums[32]{},votes[32]{},defeat[32]{};
    auto start=std::chrono::steady_clock::now();
    for(unsigned seed=2026120400;seed<2026120404;++seed){std::mt19937_64 rng(seed);
        for(int i=0;i<512;++i){auto values=evaluate(sampler.draw(rng));int best=11,cv=-1,sv=-1;
            for(auto m:values){best=std::min(best,m.tricks);sums[m.card]+=m.tricks;defeat[m.card]+=m.tricks<6;if(m.card==card("C8"))cv=m.tricks;if(m.card==card("S8"))sv=m.tricks;}
            for(auto m:values)votes[m.card]+=m.tricks==best;
            check(cv>=0&&sv>=0,"missing candidate");++regret[cv-best];++compare8[(cv>sv)-(cv<sv)+1];
        }
    }
    for(Mask m=x.own;m;m&=m-1){int c=std::countr_zero(m);std::cout<<name(c)<<" sum="<<sums[c]<<" optimal="<<votes[c]<<" defeated="<<defeat[c]<<" / 2048\n";}
    std::cout<<"regret";for(int v:regret)std::cout<<" "<<v;
    std::cout<<"\nC8 vs S8 better/tie/worse";for(int v:compare8)std::cout<<" "<<v;
    std::cout<<"\nelapsed_s="<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
