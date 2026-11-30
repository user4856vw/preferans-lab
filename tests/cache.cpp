#include "engine.hpp"
#include "training.hpp"
#include "table_game.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <numeric>
#include <stdexcept>
using namespace pref;
void check(bool b){if(!b)throw std::runtime_error("cache correctness regression");}
using Clock=std::chrono::steady_clock;
int main(int argc,char**){
    bool performance=argc>1;
    std::mt19937_64 rng(202611301);
    std::array<int,deck> ids;std::iota(ids.begin(),ids.end(),0);
    // Warm both caches/solver once; timing excludes initial static initialization.
    Position small;small.hand={bit(0),bit(1),bit(2)};optimized_uncached(small);
    // Test canonical equivalence against old uncached solver for each suit,
    // trump, misere, seat rotation, and partial trick.
    unsigned comparisons=0;
    for(int size=1;size<=5;++size)for(int mode=0;mode<6;++mode)for(int trial=0;trial<20;++trial){
        std::shuffle(ids.begin(),ids.end(),rng);
        Position p;p.leader=trial%3;p.declarer=(trial/3)%3;p.trump=std::min(mode,no_trump);p.misere=mode==5;
        for(int i=0;i<3*size;++i)p.hand[i%3]|=bit(ids[i]);
        for(int step=0;step<3;++step){
            int baseline=optimized_uncached(p);check(optimized(p)==baseline);
            // Cyclic seat rotation and reversal of suit ordering, including trump.
            Position q=p;q.hand={};q.leader=(p.leader+1)%3;q.declarer=(p.declarer+1)%3;
            auto map=[](int c){return (3-c/8)*8+c%8;};
            q.trump=p.trump==no_trump?no_trump:3-p.trump;
            for(int i=0;i<3;++i)for(Mask m=p.hand[i];m;m&=m-1)q.hand[(i+1)%3]|=bit(map(std::countr_zero(m)));
            for(unsigned i=0;i<p.table.size();++i)q.table[i]=map(p.table[i]);
            check(optimized_uncached(q)==baseline&&optimized(q)==baseline);++comparisons;
            if(!legal(p))break;p=play(p,std::countr_zero(legal(p))).first;
        }
    }
    std::cout<<comparisons<<" canonical equivalence cases passed\n";
    // Build identical sampled worlds ahead of timing, so the timings compare
    // double-dummy solving, not random generation. Repeat all worlds as in
    // a known/open position; separately measure truly uncertain hands.
    for(int size:{3,6,10})for(int mode:{0,4,5})for(bool repeated:{false,true}){
        if(!performance&&size==10)continue;
        Position p=training_deal(42+size+mode,size,std::min(mode,no_trump),mode==5);
        auto x=training_information(p,{},p.next());
        std::mt19937_64 gen(123);
        std::vector<Position> worlds;
        const int n=performance?32:8;
        for(int i=0;i<n;++i)worlds.push_back(repeated&&!worlds.empty()?worlds.front():sample(x,gen));
        reset_solver_metrics(true);std::vector<std::vector<Move>> baseline;
        auto t=Clock::now();for(const auto& w:worlds)baseline.push_back(evaluate_uncached(w));
        auto elapsed=[&](auto begin){return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();};
        double slow=elapsed(t);auto old=solver_metrics();reset_solver_metrics(true);
        t=Clock::now();
        for(unsigned i=0;i<worlds.size();++i){auto a=evaluate(worlds[i]);check(a.size()==baseline[i].size());
            for(unsigned j=0;j<a.size();++j)check(a[j].card==baseline[i][j].card&&a[j].tricks==baseline[i][j].tricks);}
        double fast=elapsed(t);auto now=solver_metrics();
        std::cout<<"cards="<<size<<" mode="<<mode<<" repeated="<<repeated<<" worlds="<<n
          <<" uncached_ms="<<slow<<" cached_ms="<<fast<<" uncached_solves="<<old.solves
          <<" cached_solves="<<now.solves<<" cache_hits="<<now.hits<<"\n";
        if(repeated)check(now.solves<old.solves);
    }
    auto d=table_deal(123,0);auto p=table_contract(d,5,d.talon);
    auto r=table_replay(p,d.talon,{});
    auto x=table_information(r,d.talon,true); // fully known synthetic exposure
    auto exact=evaluate_uncached(p);
    auto a=training_estimates(x,32,42,0);check(a.size()==exact.size());
    int best=11;for(auto m:exact)best=std::min(best,m.tricks);
    for(unsigned i=0;i<a.size();++i){check(a[i].card==exact[i].card&&a[i].mean==exact[i].tricks);
        check(a[i].votes==(exact[i].tricks==best?32u:0u));check(a[i].zero==(exact[i].tricks==0?32u:0u));}
    return 0;
}
