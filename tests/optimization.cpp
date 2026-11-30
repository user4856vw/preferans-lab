#include "training.hpp"
#include "table_game.hpp"
#include <chrono>
#include <algorithm>
#include <iostream>
#include <numeric>
#include <stdexcept>
using namespace pref;
void check(bool v){if(!v)throw std::runtime_error("P0/P1 correctness regression");}
using Clock=std::chrono::steady_clock;
int main(int argc,char**){
    bool perf=argc>1;
    std::mt19937_64 rng(2026120101);
    unsigned draws=0,comparisons=0;
    for(int size=1;size<=10;++size)for(int mode=0;mode<6;++mode){
        std::vector<int> path;
        auto initial=training_deal(42+size,size,std::min(mode,no_trump),mode==5);
        auto current=initial;
        for(int step=0;step<3*size;++step){
            auto x=training_information(initial,path,current.next());
            PreparedSampler sampler(x);std::mt19937_64 a(42+step),b(42+step);
            for(int i=0;i<16;++i){auto u=sample_reference(x,a),v=sampler.draw(b);check(u.hand==v.hand&&u.table==v.table);++draws;}
            check(a==b);
            int c=std::countr_zero(legal(current));path.push_back(c);current=play(current,c).first;
        }
    }
    // Compute references first so the comparison does not accidentally clear
    // the experimental generation between every reuse call.
    std::vector<Position> positions;std::vector<int> values;
    for(int mode=0;mode<6;++mode)for(int declarer=0;declarer<3;++declarer){
        for(int i=0;i<40;++i){
            auto p=training_deal(rng(),1+i%5,std::min(mode,no_trump),mode==5);
            p.declarer=declarer;p.leader=i%3;
            for(int k=0;k<3&&legal(p);++k){positions.push_back(p);values.push_back(optimized_uncached(p));p=play(p,std::countr_zero(legal(p))).first;}
        }
    }
    for(unsigned i=0;i<positions.size();++i){check(optimized_reuse_experimental(positions[i])==values[i]);++comparisons;}
    for(unsigned i=positions.size();i-->0;){check(optimized_reuse_experimental(positions[i])==values[i]);++comparisons;}
    std::cout<<"Sampler identical draws: "<<draws<<"; vendor reuse comparisons: "<<comparisons<<"\n";
    for(int size:{3,6,10}){
        if(!perf&&size>3)continue;
        auto p=training_deal(99,size,no_trump,true);auto x=training_information(p,{},p.next());
        PreparedSampler sampler(x);
        auto measure=[&](bool prepared){std::mt19937_64 g(77);auto begin=Clock::now();Mask checksum=0;for(int i=0;i<1000;++i){auto w=prepared?sampler.draw(g):sample_reference(x,g);checksum^=w.hand[1];}
            return std::pair{std::chrono::duration<double,std::milli>(Clock::now()-begin).count(),checksum};};
        auto old=measure(false),fast=measure(true);check(old.second==fast.second);
        std::cout<<"sampler cards="<<size<<" map_ms="<<old.first<<" prepared_ms="<<fast.first<<"\n";
    }
    if(perf)for(int mode=0;mode<6;++mode)for(int size:{6,10}){
        auto p=training_deal(133+mode,size,std::min(mode,no_trump),mode==5);
        auto x=training_information(p,{},p.next());PreparedSampler sampler(x);
        std::mt19937_64 g(982);std::vector<Position> children;std::vector<int> reference;
        for(int i=0;i<8;++i){auto w=sampler.draw(g);for(Mask m=legal(w);m;m&=m-1)children.push_back(play(w,std::countr_zero(m)).first);}
        auto t=Clock::now();for(const auto& q:children)reference.push_back(optimized_uncached(q));
        double base=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
        // Clear generation explicitly before timing compatible reuse.
        optimized_uncached(children.front());
        t=Clock::now();for(unsigned i=0;i<children.size();++i)check(optimized_reuse_experimental(children[i])==reference[i]);
        double fast=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
        std::cout<<"vendor TT cards="<<size<<" mode="<<mode<<" positions="<<children.size()<<" reset_ms="<<base<<" reuse_ms="<<fast<<"\\n";
    }
    for(int mode=0;mode<6;++mode)for(auto policy:{DecisionPolicy::Vote,DecisionPolicy::Mean,DecisionPolicy::Zero}){
        auto p=training_deal(90+mode,3,std::min(mode,no_trump),mode==5);auto x=training_information(p,{},p.next());
        auto r=adaptive_estimates(x,8,128,.05,47,0,policy);
        auto fixed=training_estimates(x,r.samples,47,0);check(r.samples>=8&&r.samples<=128);
        check(r.card==select_move(x,fixed,policy,0)&&r.estimates.size()==fixed.size());
        for(unsigned j=0;j<fixed.size();++j)check(r.estimates[j].card==fixed[j].card&&r.estimates[j].mean==fixed[j].mean&&r.estimates[j].votes==fixed[j].votes&&r.estimates[j].zero==fixed[j].zero);
    }
    // Single-card choice needs no statistical distinction; stop at first look.
    auto p=training_deal(1,1,no_trump,true);auto x=training_information(p,{},0);
    auto r=adaptive_estimates(x,8,128,.05,42,0,DecisionPolicy::Zero);check(r.certified&&r.samples==8);
}
