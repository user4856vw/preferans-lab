#pragma once
#include "training.hpp"
#include "misere_selection.hpp"
#include <bit>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>
namespace pref {
struct PublicPlay {int seat,card;};
// Prior of the actual synthetic deal generator, not a human bidding model.
// Given a rank-gap score g, selected-holding likelihood relative to uniform
// equals [P(G>=g)^pool-P(G>g)^pool]/P(G=g).
inline long double selected_prior(int gap,unsigned pool){
    static const auto hist=[]{
        std::array<std::array<std::uint64_t,113>,11> dp{};dp[0][0]=1;
        for(int suit=0;suit<4;++suit){
            decltype(dp) next{};
            for(unsigned m=0;m<256;++m){
                int n=std::popcount(m),g=misere_selection::rank_gaps(m,~Mask(m)&255);
                for(int k=0;k+n<=10;++k)for(int j=0;j+g<113;++j)next[k+n][j+g]+=dp[k][j];
            }dp=next;
        }return dp[10];
    }();
    if(gap<0||gap>=int(hist.size())||!hist[gap]||!pool)throw std::invalid_argument("invalid selected prior");
    long double total=std::accumulate(hist.begin(),hist.end(),0.L);
    long double ge=std::accumulate(hist.begin()+gap,hist.end(),0.L)/total;
    long double mass=hist[gap]/total,gt=std::max(0.L,ge-mass);
    // Difference of powers divided by difference, avoids cancellation.
    if(pool==1)return 1.L;
    if(gt==0)return std::pow(ge,pool)/mass;
    return std::pow(ge,pool)*(-std::expm1(pool*std::log1p(-mass/ge)))/mass;
}
inline long double discard_likelihood(Mask twelve,Mask dead){
    if(std::popcount(twelve)!=12||std::popcount(dead)!=2||(dead&~twelve))return 0;
    int target=misere_selection::rank_gaps(twelve&~dead,~twelve);unsigned ties=0;
    for(Mask a=twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        Mask d=bit(std::countr_zero(a))|bit(std::countr_zero(b));
        int g=misere_selection::rank_gaps(twelve&~d,~twelve);
        if(g<target)return 0;if(g==target)++ties;
    }
    return ties?1.L/ties:0;
}
inline long double public_likelihood(const Position& world,int initial_leader,
        Mask talon,const std::vector<PublicPlay>& history,unsigned pool,int observer,bool include_play){
    Position p=world;p.table.clear();p.leader=initial_leader;
    for(auto h:history)p.hand[h.seat]|=bit(h.card);
    Mask dead=~(p.hand[0]|p.hand[1]|p.hand[2]);
    Mask twelve=p.hand[p.declarer]|dead;
    if((talon&~twelve)||std::popcount(talon)!=2||std::popcount(dead)!=2)return 0;
    Mask prebid=twelve&~talon;
    if(std::popcount(prebid)!=10)return 0;
    long double w=selected_prior(misere_selection::rank_gaps(prebid,~prebid),pool)*discard_likelihood(twelve,dead);
    if(!include_play||w==0)return w;
    // Explicit behavioral hypothesis: actor chooses uniformly among legal cards.
    // Our real opponents use PIMC, so this is deliberately misspecified;
    // compare against bid-only and uniform-prior controls, never deploy blindly.
    for(auto h:history){
        if(p.next()!=h.seat)return 0;
        Mask m=legal(p);if(!(m&bit(h.card)))return 0;
        if(h.seat!=observer)w/=std::popcount(m);
        p=play(p,h.card).first;
    }
    return w;
}
struct InferredDecision {int card=-1;double ess=0;bool fallback=false;};
inline InferredDecision inferred_sochi(const InformationSet& x,unsigned budget,std::uint64_t seed,int taken,
        int initial_leader,Mask talon,const std::vector<PublicPlay>& history,unsigned pool,bool play_model){
    if(!budget)throw std::invalid_argument("invalid inference budget");
    PreparedSampler sampler(x);auto n=std::min<std::uint64_t>(budget,sampler.world_count());
    bool exact=sampler.world_count()<=budget;
    std::mt19937_64 rng(seed);
    std::vector<int> cards;std::vector<long double> sums,mean;
    long double sw=0,sw2=0;
    for(unsigned i=0;i<n;++i){
        auto p=exact?sampler.at(i):sampler.draw(rng);
        auto w=public_likelihood(p,initial_leader,talon,history,pool,x.observer,play_model);
        if(w<=0)continue;
        auto moves=evaluate(p);sw+=w;sw2+=w*w;
        if(cards.empty()){for(auto m:moves)cards.push_back(m.card);sums.resize(cards.size());mean.resize(cards.size());}
        for(unsigned j=0;j<moves.size();++j){int k=taken+moves[j].tricks;sums[j]+=w*(k==0?1:-k);mean[j]+=w*k;}
    }
    if(sw<=0){auto a=world_estimates(x,budget,seed,taken,true);return {select_move(x,a.estimates,DecisionPolicy::ScoreSochi,taken),0,true};}
    bool declarer=x.observer==x.declarer;unsigned best=0;
    for(unsigned i=1;i<cards.size();++i)if(declarer?(sums[i]>sums[best]||(sums[i]==sums[best]&&mean[i]<mean[best])):(sums[i]<sums[best]||(sums[i]==sums[best]&&mean[i]>mean[best])))best=i;
    return {cards[best],double(sw*sw/sw2),false};
}
}
