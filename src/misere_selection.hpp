#pragma once
#include "engine.hpp"
#include <algorithm>
#include <bit>
#include <limits>
#include <numeric>
#include <stdexcept>
namespace pref::misere_selection {
// Sum of lower cards outside the holding/known dead cards, counted for each
// retained card. A descriptive risk feature, not a probability or human bid model.
inline int rank_gaps(Mask holding,Mask possible_opponents){
    int score=0;
    for(Mask h=holding;h;h&=h-1){
        int c=std::countr_zero(h),base=(c/ranks)*ranks;
        for(int r=c%ranks+1;r<ranks;++r)score+=bool(possible_opponents&bit(base+r));
    }
    return score;
}
inline Mask candidate(std::mt19937_64& rng){
    std::array<int,deck> ids;std::iota(ids.begin(),ids.end(),0);
    std::shuffle(ids.begin(),ids.end(),rng);
    Mask h=0;for(int i=0;i<10;++i)h|=bit(ids[i]);return h;
}
inline Mask select_holding(unsigned pool,std::mt19937_64& rng){
    if(!pool)throw std::invalid_argument("selection pool must be positive");
    Mask best=0;int low=std::numeric_limits<int>::max();
    for(unsigned i=0;i<pool;++i){
        Mask h=candidate(rng);int g=rank_gaps(h,~h);
        // First tied candidate is an unbiased draw conditional on its score.
        if(g<low){best=h;low=g;}
    }
    return best;
}
inline Mask select_discard(Mask twelve,std::mt19937_64& rng){
    if(std::popcount(twelve)!=12)throw std::invalid_argument("need twelve visible cards");
    int low=std::numeric_limits<int>::max();std::vector<Mask> best;
    for(Mask a=twelve;a;a&=a-1){
        int i=std::countr_zero(a);
        for(Mask b=a&(a-1);b;b&=b-1){
            int j=std::countr_zero(b);Mask dead=bit(i)|bit(j);
            int score=rank_gaps(twelve&~dead,~twelve);
            if(score<low){low=score;best.clear();}
            if(score==low)best.push_back(dead);
        }
    }
    return best[std::uniform_int_distribution<std::size_t>(0,best.size()-1)(rng)];
}
struct SelectedDeal {Position position;Mask prebid,talon,discard;};
inline SelectedDeal selected_deal(unsigned pool,int leader,int declarer,std::mt19937_64& rng){
    if(leader<0||leader>=seats||declarer<0||declarer>=seats)throw std::invalid_argument("invalid seat");
    // Crucially: choose the bid holding BEFORE generating actual concealed hands.
    Mask own=select_holding(pool,rng);
    std::vector<int> rest;for(Mask m=~own;m;m&=m-1)rest.push_back(std::countr_zero(m));
    std::shuffle(rest.begin(),rest.end(),rng);
    Mask talon=bit(rest[0])|bit(rest[1]);
    Mask twelve=own|talon;Mask discard=select_discard(twelve,rng);
    Position p;p.misere=true;p.trump=no_trump;p.leader=leader;p.declarer=declarer;
    p.hand[declarer]=twelve&~discard;
    for(int i=0;i<20;++i)p.hand[(declarer+1+i%2)%seats]|=bit(rest[i+2]);
    validate(p);
    return {p,own,talon,discard};
}
}
