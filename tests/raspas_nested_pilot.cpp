#include "raspas_nested.hpp"
#include <iostream>
#include <chrono>
using namespace pref;
namespace rr=raspas_public;namespace rn=raspas_nested;namespace c=competitive;
using Clock=std::chrono::steady_clock;
struct End {std::array<int,3> tricks{};std::uint64_t own_ns=0,total_ns=0;rn::Metrics metrics;};
End play(const c::Raspas& actual,const rr::View& start,int seat,int cohort,unsigned cap,std::uint64_t analysis){
    rr::PublicSimulation sim(actual,start);End e;auto begin=Clock::now();
    while(!sim.done()){
        auto v=sim.view();int card;
        auto seed=rr::decision_seed(analysis,v.played);
        if(v.actor()==seat){
            auto t=Clock::now();
            card=cap?rn::choose(v,32,seed,cap,e.metrics).card:rr::choose(v,32,seed).card;
            e.own_ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count();
        }else card=cohort?rr::choose(v,32,seed).card:c::raspas_greedy(rr::actor_turn(v));
        rr::require(rr::legal(v)&bit(card),"illegal selected move");sim.play(card);
    }
    e.total_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count();
    e.tricks=sim.totals();rr::require(e.tricks[0]+e.tricks[1]+e.tricks[2]==10,"terminal totals");
    for(int p=0;p<3;p++)rr::require(e.tricks[p]>=start.tricks[p],"lost already won trick");
    return e;
}
int main(int argc,char** argv){try{
    if(argc!=4)throw std::invalid_argument("usage: bench convention shard deals");
    int cv=std::stoi(argv[1]),shard=std::stoi(argv[2]);unsigned n=std::stoul(argv[3]);
    rr::require(cv>=0&&cv<3&&shard>=0&&shard<=1&&n>0,"pilot arguments");
    auto convention=static_cast<c::Convention>(cv);
    std::mt19937_64 dr(0xa6c8c85b197fd605ULL+cv*17+shard),ar(0x349206472c351c89ULL+cv*31+shard);
    std::cout<<"convention,shard,deal,seat,cohort,cap,base0,base1,base2,new0,new1,new2,base_own_ns,new_own_ns,base_total_ns,new_total_ns,root_worlds,root_candidates,requests,forced,cache_hits,exact_calls,fallback_calls,inner_worlds,peak_cache\n";
    for(unsigned i=0;i<n;i++){
        auto d=table_deal(dr(),(i+shard)%3);auto analysis=ar();
        // Same policy-generated prefix for all arms, independent of candidates.
        rr::View v;std::vector<int> hist;auto actual=rr::replay(d,convention,hist,v);
        while(actual.played<15){hist.push_back(c::raspas_greedy(rr::actor_turn(v)));actual=rr::replay(d,convention,hist,v);}
        rr::Sampler sampler(v);auto alt=sampler.at(sampler.count()-1);
        auto alternate=rr::public_view(alt,v.seen,v.voids);rr::require(alternate==v,"public invariance");
        auto key=rr::decision_seed(analysis,v.played);
        rn::Metrics a,b,g;
        rr::require(rn::choose(v,32,key,0,g)==rr::choose(v,32,key),"cap-zero baseline parity");
        rr::require(rn::choose(v,32,key,32,a)==rn::choose(alternate,32,key,32,b),"hidden substitution");
        for(int seat=0;seat<3;seat++)for(int cohort=0;cohort<2;cohort++){
            // Rotate timing order, keeping the deterministic result and
            // common baseline independent of the order of experiments.
            std::array<End,3> e;
            constexpr std::array<unsigned,3> caps{0,8,32};
            for(int j=0;j<3;j++){int k=(j+i+seat+cohort)%3;e[k]=play(actual,v,seat,cohort,caps[k],analysis);}
            for(int k=1;k<3;k++){
                const auto& x=e[0];const auto& y=e[k];const auto& m=y.metrics;
                std::cout<<cv<<','<<shard<<','<<i<<','<<seat<<','<<cohort<<','<<caps[k];
                for(int t:x.tricks)std::cout<<','<<t;
                for(int t:y.tricks)std::cout<<','<<t;
                std::cout<<','<<x.own_ns<<','<<y.own_ns<<','<<x.total_ns<<','<<y.total_ns
                <<','<<m.root_worlds<<','<<m.root_candidates<<','<<m.requests<<','<<m.forced<<','<<m.cache_hits<<','<<m.exact_calls<<','<<m.fallback_calls<<','<<m.inner_worlds<<','<<m.peak_cache<<'\n';
            }
        }
    }
    std::cerr<<"deals="<<n<<" paired_suffixes="<<12*n<<" actual_suffix_games="<<18*n<<" cap_zero_and_hidden_checks="<<n<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
