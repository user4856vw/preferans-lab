#pragma once
#include "engine.hpp"
#include <bit>
#include <stdexcept>
namespace pref {
// Opening lead by declarer must be made before the defenders' hands are exposed.
inline bool misere_exposed(bool open,int first,int declarer,unsigned played){
    return open && (first!=declarer || played!=0);
}
// Public remaining defenders' holdings ONLY; the declarer's mask is always zero.
// The exact sampler already respects seat capacities and exclusions. Fixing a
// visible seat to its published cards therefore forces that seat's allocation.
inline void constrain_exposed_defenders(InformationSet& x,const std::array<Mask,seats>& visible){
    if(!x.misere||visible[x.declarer]!=0)throw std::invalid_argument("invalid misere exposure");
    Mask seen=0;
    for(int s=0;s<seats;++s)if(s!=x.declarer){
        Mask h=visible[s];
        if(std::popcount(h)!=x.remaining[s]||(seen&h)||(h&x.forbidden[s]))
            throw std::invalid_argument("inconsistent exposed cards");
        seen|=h;
        if(s==x.observer){
            if(h!=x.own)throw std::invalid_argument("exposed own hand mismatch");
        }else{
            if(h&~x.unseen)throw std::invalid_argument("exposure outside unseen cards");
            x.forbidden[s]|=~h;
        }
    }
}
}
