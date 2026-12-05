#pragma once
#include "competitive.hpp"
namespace pref::research {
// Explicit opt-in; production callers unchanged. Historical reference
// verified for sufficient mountain only. Refuse ambiguous overflow instead
// of inventing a conversion from mountain to double-valued pool points.
enum class LeningradClean {ExistingOneTrick, HistoricalTwoTricks};
inline competitive::Ledger settlement_with_clean_profile(const competitive::Raspas& r,unsigned streak,
    const std::array<int,3>& mountain,LeningradClean profile){
    if(profile!=LeningradClean::ExistingOneTrick&&profile!=LeningradClean::HistoricalTwoTricks)
        throw std::invalid_argument("unknown clean reward profile");
    if(profile==LeningradClean::ExistingOneTrick)return competitive::raspas_settlement(r,streak,mountain);
    if(!competitive::leningrad(r.convention))throw std::invalid_argument("Leningrad-only profile");
    if(std::accumulate(r.tricks.begin(),r.tricks.end(),0)!=10||
       std::any_of(r.tricks.begin(),r.tricks.end(),[](int t){return t<0||t>10;})||
       std::any_of(mountain.begin(),mountain.end(),[](int t){return t<0;}))
        throw std::invalid_argument("invalid settlement state");
    const int price=2*(1+std::min(streak,2u));
    competitive::Ledger l;
    for(int i=0;i<3;++i){
        if(r.tricks[i])l.mountain[i]=price*r.tricks[i];
        else{
            if(mountain[i]<2*price)throw std::domain_error("historical clean reward overflow not specified");
            l.mountain[i]=-2*price;
        }
    }
    return l;
}
}
