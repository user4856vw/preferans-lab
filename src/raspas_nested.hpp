#pragma once
#include "raspas_public.hpp"
#include <map>
#include <tuple>
namespace pref::raspas_nested {
namespace rr=raspas_public;namespace c=competitive;
// One-level nested public rollout: every simulated actor uses ONLY its
// own projected information set. At small support enumerate that actor's
// allocations, evaluating each candidate with the existing local policy.
// No omniscient max-n, behavior weighting, financial objective, or Android path.
struct Metrics {
    std::uint64_t root_worlds=0,root_candidates=0,requests=0,forced=0,cache_hits=0,exact_calls=0,fallback_calls=0,inner_worlds=0,peak_cache=0;
};
class Continuation {
    using Key=std::tuple<Mask,Mask,std::array<Mask,3>,std::array<int,3>,std::array<int,3>,std::vector<int>,std::array<int,2>,int,int,unsigned,c::Convention>;
    unsigned cap_;
    Metrics& metrics_;
    std::map<Key,int> memo_;
    static Key key(const rr::View& v){return {v.own,v.seen,v.voids,v.remaining,v.tricks,v.table,v.talon,v.leader,v.first,v.played,v.convention};}
public:
    Continuation(unsigned cap,Metrics& m):cap_(cap),metrics_(m){}
    int choose(const rr::View& v){
        ++metrics_.requests;Mask legal=rr::legal(v);rr::require(legal!=0,"empty continuation legal set");
        if(std::has_single_bit(legal)){++metrics_.forced;return std::countr_zero(legal);}
        if(!cap_){++metrics_.fallback_calls;return c::raspas_greedy(rr::actor_turn(v));}
        auto k=key(v);
        if(auto it=memo_.find(k);it!=memo_.end()){++metrics_.cache_hits;return it->second;}
        rr::Sampler s(v);int card;
        if(s.count()<=cap_){
            auto r=rr::choose(v,cap_,0); // exact support: seed cannot change result
            rr::require(r.exact&&r.support==s.count(),"inner allocation not exhaustive");
            ++metrics_.exact_calls;metrics_.inner_worlds+=r.worlds;card=r.card;
        }else{++metrics_.fallback_calls;card=c::raspas_greedy(rr::actor_turn(v));}
        memo_.emplace(std::move(k),card);
        metrics_.peak_cache=std::max<std::uint64_t>(metrics_.peak_cache,memo_.size());
        return card;
    }
};
// Separate research entry point. Endgame-only pilot (five remaining tricks)
// and explicit computational caps; no policy parameters derived from Kaplun.
inline rr::Result choose(const rr::View& v,unsigned budget,std::uint64_t seed,unsigned cap,Metrics& metrics){
    rr::require(v.played>=15&&v.played<30&&budget>=1&&budget<=512&&cap<=512,"nested pilot scope");
    rr::Sampler sampler(v);Mask moves=rr::legal(v);rr::require(moves!=0,"empty root legal set");
    rr::Result out;out.support=sampler.count();
    if(std::has_single_bit(moves)){out.card=std::countr_zero(moves);return out;}
    out.exact=out.support<=budget;out.worlds=unsigned(std::min<std::uint64_t>(out.support,budget));metrics.root_worlds+=out.worlds;
    std::mt19937_64 rng(seed);
    Continuation policy(cap,metrics);
    for(unsigned i=0;i<out.worlds;i++){
        auto w=sampler.at(out.exact?i:std::uniform_int_distribution<std::uint64_t>(0,out.support-1)(rng));
        for(Mask m=moves;m;m&=m-1){
            int card=std::countr_zero(m);++metrics.root_candidates;
            rr::PublicSimulation sim(w,v);sim.play(card);
            while(!sim.done())sim.play(policy.choose(sim.view()));
            auto t=sim.totals();rr::require(t[0]+t[1]+t[2]==10,"trick conservation");
            out.sums[card]+=t[v.actor()];
        }
    }
    out.card=c::raspas_greedy(rr::actor_turn(v));
    for(Mask m=moves;m;m&=m-1){int card=std::countr_zero(m);if(out.sums[card]<out.sums[out.card])out.card=card;}
    return out;
}
}
