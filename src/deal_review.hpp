#pragma once
#include "table_game.hpp"
#include <sstream>
namespace pref::review {
// Presentation only. Callers must establish a terminal legal history.
inline std::string json(const TableDeal& deal,const std::array<Mask,seats>& played,
                        Mask discard,bool unplayed){
    auto check=[](const std::array<Mask,seats>& hands,Mask two){
        Mask seen=two;
        if(std::popcount(two)!=2)throw std::logic_error("review two-card mask");
        for(Mask h:hands){
            if(std::popcount(h)!=10||(h&seen))throw std::logic_error("review partition");
            seen|=h;
        }
        if(seen!=~Mask{0})throw std::logic_error("review incomplete deck");
    };
    check(deal.hands,deal.talon);check(played,discard?discard:deal.talon);
    std::ostringstream o;
    auto hands=[&](const auto& a){o<<'['<<a[0]<<','<<a[1]<<','<<a[2]<<']';};
    o<<"{\"original\":";hands(deal.hands);o<<",\"after\":";hands(played);
    o<<",\"talon\":"<<deal.talon<<",\"talonOrder\":["<<deal.own_order.at(10)<<','<<deal.own_order.at(11)<<']'<<",\"discard\":"<<discard
     <<",\"unplayed\":"<<(unplayed?"true":"false")<<'}';
    return o.str();
}
}
