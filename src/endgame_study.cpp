#include "endgame.hpp"
#include "training.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <stdexcept>
using namespace pref;
using Clock=std::chrono::steady_clock;
void check(bool v){if(!v)throw std::runtime_error("endgame probe mismatch");}
int main(int argc,char** argv){
    int depth=argc>1?std::stoi(argv[1]):3;auto t=Clock::now();
    EndgameTable db(depth);
    std::cout<<"depth="<<depth<<" entries="<<db.size()<<" bytes="<<(16+18*db.size())<<" generation_s="<<std::chrono::duration<double>(Clock::now()-t).count()<<std::endl;
    if(argc>2){std::ofstream o(argv[2],std::ios::binary);db.write(o);}
    std::mt19937_64 rng(2026120104);
    for(int size=depth;size<=std::min(10,depth+3);++size)for(int mode=0;mode<6;++mode){
        std::vector<Position> positions;std::vector<int> expected;
        for(int i=0;i<24;++i){
            auto p=training_deal(rng(),size,std::min(mode,no_trump),mode==5);p.leader=i%3;p.declarer=(i/3)%3;
            for(int step=0;step<3&&legal(p);++step){positions.push_back(p);p=play(p,std::countr_zero(legal(p))).first;}
        }
        t=Clock::now();for(const auto& p:positions)expected.push_back(optimized_uncached(p));
        double baseline=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
        auto before=db.hits();auto misses=db.misses();
        t=Clock::now();for(unsigned i=0;i<positions.size();++i)check(optimized_tablebase_experimental(positions[i],db)==expected[i]);
        double cached=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
        if(size<=4)for(unsigned i=0;i<positions.size();++i)check(exhaustive(positions[i])==expected[i]);
        std::cout<<"cards="<<size<<" mode="<<mode<<" checks="<<positions.size()<<" baseline_ms="<<baseline<<" tablebase_ms="<<cached<<" hits="<<(db.hits()-before)<<" misses="<<(db.misses()-misses)<<std::endl;
        check(db.misses()==misses);
    }
    check(db.hits()>0);
}
