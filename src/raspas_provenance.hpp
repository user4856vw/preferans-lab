#pragma once
#include "raspas_public.hpp"
namespace pref::raspas_public {
// The information available to a policy and the scope of its evaluation are
// independent. Enumerating all allocations is not solving all continuations.
enum class DecisionKind {None,Forced,Heuristic,Sampled,Exhaustive};
struct Provenance {
    DecisionKind kind=DecisionKind::None;
    unsigned evaluated=0;
    std::uint64_t support=0; // 0 = not computed, not zero possible worlds
    bool operator==(const Provenance&)const=default;
};
inline const char* kind_name(DecisionKind kind){
    switch(kind){
        case DecisionKind::Forced:return "forced";
        case DecisionKind::Heuristic:return "heuristic";
        case DecisionKind::Sampled:return "sampled_rollout";
        case DecisionKind::Exhaustive:return "exhaustive_rollout";
        default:return "none";
    }
}
inline const char* policy_name(DecisionKind kind){
    switch(kind){
        case DecisionKind::Forced:return "rules";
        case DecisionKind::Heuristic:return "local_heuristic";
        case DecisionKind::Sampled:case DecisionKind::Exhaustive:return "greedy_continuation";
        default:return "none";
    }
}
inline Provenance provenance(const View& v,const Result& r,bool rollout){
    if(r.card<0)return {};
    Mask moves=legal(v);
    require(r.card<32&&(moves&bit(r.card)),"illegal recommendation");
    if(std::has_single_bit(moves)){
        require(!r.worlds&&!r.exact,"forced decision not evaluated");
        return {DecisionKind::Forced,0,r.support};
    }
    if(!rollout){
        require(!r.worlds&&!r.exact&&!r.support,"heuristic must not claim rollout");
        return {DecisionKind::Heuristic,0,0};
    }
    require(r.worlds&&r.support>=r.worlds&&r.exact==(r.support==r.worlds),"invalid rollout provenance");
    return {r.exact?DecisionKind::Exhaustive:DecisionKind::Sampled,r.worlds,r.support};
}
// One entry point for both hint and automatic move. Capture is optional and
// cannot alter the chosen action. A forced move requires no continuation.
struct Decision {
    Result result{};
    Provenance origin{};
    Outcomes evidence{};
};
inline Decision decide(const View& v,bool rollout,unsigned budget,std::uint64_t seed,bool capture=false){
    Decision d;
    Mask moves=legal(v);require(moves!=0,"empty legal raspas");
    if(rollout){
        if(capture){d.evidence=outcomes(v,budget,seed);d.result=d.evidence.decision;}
        else d.result=choose(v,budget,seed);
    }else d.result.card=c::raspas_greedy(actor_turn(v));
    d.origin=provenance(v,d.result,rollout);
    return d;
}
// A human-facing diagnostic can describe only that human's information set.
// Opponent action is needed to advance the game, its private support/counts
// are not. No actual deal argument accepted by this function.
inline Provenance visible_provenance(const View& v,const Decision& d,int viewer){
    return v.actor()==viewer?d.origin:Provenance{};
}
}
