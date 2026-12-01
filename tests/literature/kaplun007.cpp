#include "engine.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){
    check(s.size()==2,"bad card");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);
    check(a<4&&b<8,"bad card");return int(8*a+b);
}
Mask hand(const char* s){Mask h=0;std::istringstream in(s);for(std::string c;in>>c;){check(!(h&bit(card(c))),"duplicate");h|=bit(card(c));}return h;}
Position root(){
    Position p;p.trump=0;p.declarer=2;p.leader=0;
    p.hand={hand("SQ S8 S7 HK HQ HT DQ D9 CQ CT"),hand("S9 HJ H9 DT D8 D7 CA CK CJ C7"),hand("SA SK SJ ST HA H8 H7 DA DK DJ")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("C9 C8"),"discard");return p;
}
constexpr const char* history[]={"HK","H9","HA","SA","S7","S9","H7","HT","HJ","D7","DK","D9","H8","HQ","CA","CQ","C7","ST","DJ","DQ","D8","CT","CK","SJ","SK","S8","DT","DA","SQ","CJ"};
Position replay(Position p,unsigned n,int& taken,std::array<int,3>& wins){
    taken=0;wins={};for(unsigned i=0;i<n;++i){auto [q,g]=play(p,card(history[i]));p=q;taken+=g;if(p.table.empty())++wins[p.leader];}return p;
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();
    int taken;std::array<int,3> wins;
    auto end=replay(root(),30,taken,wins);check(wins==std::array<int,3>{3,1,6}&&taken==6&&!legal(end),"historical replay");
    auto p=replay(root(),18,taken,wins);check(taken==4&&p.next()==2&&p.table.empty(),"critical position");
    auto a=evaluate(p);int expected[]={7,6,7,6};
    check(a.size()==4,"candidate count");for(unsigned i=0;i<4;++i)check(a[i].tricks+taken==expected[i],"actual values");
    Mask u=p.hand[0]|p.hand[1];unsigned n=0;
    std::array<std::array<int,11>,4> hist{};
    std::array<int,4> lengths{};
    for(Mask h=u;;h=(h-1)&u){
        if(std::popcount(h)==4&&((u^h)&255u)==0){
            auto original=root();original.hand[0]=(original.hand[0]^p.hand[0])|h;original.hand[1]=(original.hand[1]^p.hand[1])|(u^h);
            validate(original);int g;std::array<int,3> w;
            auto q=replay(original,18,g,w);check(q.hand[0]==h&&q.hand[1]==(u^h)&&g==4,"world history");
            auto x=evaluate(q),y=evaluate_uncached(q);check(x.size()==4&&y.size()==4,"world move count");
            for(unsigned i=0;i<4;++i){auto [z,k]=play(q,x[i].card);check(x[i].card==y[i].card&&x[i].tricks==y[i].tricks&&x[i].tricks==k+exhaustive(z),"independent exhaustive mismatch");++hist[i][g+x[i].tricks];}
            ++lengths[1+std::popcount(h&(255u<<16))];++n;
        }if(!h)break;
    }
    check(n==15&&lengths==std::array<int,4>{0,3,9,3},"feasible support");
    check(hist[0][7]==15&&hist[1][5]==3&&hist[1][6]==11&&hist[1][7]==1&&hist[2][6]==3&&hist[2][7]==12&&hist[3][6]==12&&hist[3][7]==3,"world histogram");
    std::cout<<"AK007 replay and 60 exact candidate values passed; 15 worlds, DD successes SK/SJ/DA/DJ=15/1/12/3\n";
    if(argc>1){std::vector<double> times;for(int i=0;i<101;++i){reset_solver_metrics(true);auto t=std::chrono::steady_clock::now();auto v=evaluate(p);times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count());check(v.size()==4,"timing");for(unsigned j=0;j<4;++j)check(v[j].tricks+4==expected[j],"timed value");}std::sort(times.begin(),times.end());std::cout<<"median_ms="<<times[50]<<" p95_ms="<<times[95]<<"\n";}
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
