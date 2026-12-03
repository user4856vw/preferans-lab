#include "competitive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
constexpr Mask twelve=bit(0)|bit(1)|bit(2)|bit(3)|bit(8)|bit(10)|bit(16)|bit(18)|bit(23)|bit(24)|bit(26)|bit(31);
constexpr int pilot=128,holdout=384,N=pilot+holdout;
constexpr unsigned extra_limit=2048;
const char* modes[]={"S","H","D","C","NT","M"};
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
std::string name(int id){return {"SHDC"[id/8],"AKQJT987"[id%8]};}
void show(Mask m){std::cout<<"[";bool first=true;for(;m;m&=m-1){if(!first)std::cout<<",";first=false;std::cout<<"\""<<name(std::countr_zero(m))<<"\"";}std::cout<<"]";}
Position pos(int mode,Mask discard,Mask west){
    Position p;p.hand={twelve&~discard,west,~(twelve|west)};
    p.leader=0;p.declarer=0;p.trump=std::min(mode,no_trump);p.misere=mode==5;
    return p;
}
// Removing dead ranks and permuting nontrump suits gives a bijection of
// the entire uniform allocation population, preserving the trick objective.
std::array<unsigned,4> key(int mode,Mask discard){
    std::array<unsigned,4> k{};
    for(int s=0;s<4;++s){
        unsigned x=1;for(int r=0;r<8;++r){Mask b=bit(8*s+r);if(!(discard&b))x=(x<<1)|bool(twelve&b);}
        k[s]=x;
    }
    if(mode<4){std::swap(k[0],k[mode]);std::sort(k.begin()+1,k.end());}
    else std::sort(k.begin(),k.end());
    return k;
}
auto classes(int mode){
    std::map<std::array<unsigned,4>,std::vector<Mask>> seen;
    for(Mask a=twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        Mask d=bit(std::countr_zero(a))|bit(std::countr_zero(b));seen[key(mode,d)].push_back(d);
    }
    return seen;
}
int score3(const c::Ledger& l,int conv){
    int mult=conv==2?2:1;
    return 10*(mult*(2*l.pool[0]-l.pool[1]-l.pool[2])+l.mountain[1]+l.mountain[2]-2*l.mountain[0])
        +3*(l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0]);
}
void independent_api_check(const Position& p,int v){
    validate(p);auto a=evaluate_uncached(p);int r=p.misere?11:-1;
    for(auto m:a)r=p.misere?std::min(r,m.tricks):std::max(r,m.tricks);
    check(r==v&&optimized(p)==v,"witness evaluator disagreement");
}
int main(){
    check(std::popcount(twelve)==12,"hand size");
    std::vector<int> unknown;for(int i=0;i<32;++i)if(!(twelve&bit(i)))unknown.push_back(i);
    std::vector<Mask> worlds;
    for(unsigned m=0;m<(1u<<20);++m)if(std::popcount(m)==10){
        Mask w=0;for(unsigned z=m;z;z&=z-1)w|=bit(unknown[std::countr_zero(z)]);
        worlds.push_back(w);
    }
    check(worlds.size()==184756,"world count");
    std::mt19937_64 rng(2026120308ULL);
    std::shuffle(worlds.begin(),worlds.end(),rng);
    std::cout<<"META {\"population\":"<<worlds.size()<<",\"pilot\":"<<pilot<<",\"holdout\":"<<holdout<<",\"seed\":2026120308,\"extra_limit_per_class\":"<<extra_limit<<"}"<<std::endl;
    std::cout<<"WORLDS [";for(int i=0;i<N;++i){if(i)std::cout<<",";std::cout<<worlds[i];}std::cout<<"]"<<std::endl;
    unsigned count=0;
    for(int mode=0;mode<6;++mode){
        auto cs=classes(mode);
        unsigned mapped=0;
        for(auto& [k,ds]:cs){
            mapped+=ds.size();Mask d=ds[0];
            // Prefer the actual proposed discard as representative when its
            // structural class contains it, for meaningful paired comparisons.
            constexpr Mask proposed=bit(23)|bit(31);
            if(std::find(ds.begin(),ds.end(),proposed)!=ds.end())d=proposed;
            std::vector<int> values;int hostile=mode==5?-1:11;Mask witness=0;
            auto record=[&](Mask w,int v){
                if((mode==5&&v>hostile)||(mode!=5&&v<hostile)){hostile=v;witness=w;}
            };
            for(int j=0;j<N;++j){
                auto p=pos(mode,d,worlds[j]);int v=optimized(p);
                check(v>=0&&v<=10,"solver range");
                values.push_back(v);record(worlds[j],v);
            }
            // An explicit adversarial witness disproves a universal claim.
            // Failure to find one within this bounded search is NOT a proof.
            unsigned extra=0;
            auto disproves=[&](){return mode==5?hostile>=1:hostile<=7;};
            for(unsigned j=N;!disproves()&&extra<extra_limit;++j,++extra){
                int v=optimized(pos(mode,d,worlds[j]));record(worlds[j],v);
            }
            independent_api_check(pos(mode,d,witness),hostile);
            std::cout<<"CLASS {\"id\":"<<++count<<",\"mode\":\""<<modes[mode]<<"\",\"discard\":";show(d);
            std::cout<<",\"members\":[";bool first=true;for(Mask x:ds){if(!first)std::cout<<",";first=false;show(x);}
            std::cout<<"],\"hostile_tricks\":"<<hostile<<",\"hostile_west\":"<<witness<<",\"hostile_west_cards\":";show(witness);
            std::cout<<",\"hostile_east_cards\":";show(~(twelve|witness));
            std::cout<<",\"refutes_higher_guarantee\":"<<(disproves()?"true":"false")<<",\"extra\":"<<extra<<",\"samples\":[";
            for(unsigned j=0;j<values.size();++j){if(j)std::cout<<",";std::cout<<values[j];}
            std::cout<<"]}"<<std::endl;
        }
        check(mapped==66,"missing discard class members");
        std::cerr<<"MODE_DONE "<<modes[mode]<<" classes="<<cs.size()<<std::endl;
    }
    check(count==162,"class count mismatch");
    // Score conditional on a played contract, fixed single whister.
    // Two-whister bounds over every possible individual defensive split;
    // no assumption that the trick-optimal continuation optimizes this split.
    for(int conv=0;conv<3;++conv)for(int level=0;level<=10;++level){
        if(level>0&&level<6)continue;
        int bid=level==0?c::misere_bid:c::rank(level,0);
        int prev=0;
        for(int t=0;t<=10;++t){
            int single=0,lo=1000000,hi=-1000000;
            for(int w=0;w<=10-t;++w){
                auto a=c::settlement(0,bid,level?2:0,{t,w,10-t-w},true,static_cast<c::Convention>(conv));
                int x=score3(a,conv);
                if(w==0)single=x;else check(single==x,"single-whister score depends on split");
                auto b=c::settlement(0,bid,level?6:0,{t,w,10-t-w},true,static_cast<c::Convention>(conv));
                int y=score3(b,conv);lo=std::min(lo,y);hi=std::max(hi,y);
            }
            if(t)check(level?single>=prev:single<=prev,"nonmonotone single-whister utility");
            prev=single;
            std::cout<<"SCORE {\"convention\":"<<conv<<",\"level\":"<<level<<",\"tricks\":"<<t<<",\"single_thirds\":"<<single<<",\"both_low_thirds\":"<<lo<<",\"both_high_thirds\":"<<hi<<"}"<<std::endl;
        }
    }
}
