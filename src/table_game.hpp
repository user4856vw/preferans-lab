#pragma once
#include "engine.hpp"
#include "misere_exposure.hpp"
#include <algorithm>
#include <bit>
#include <numeric>
#include <stdexcept>
namespace pref {
struct TableDeal {std::array<Mask,seats> hands{};Mask talon=0;std::vector<int> own_order;int leader=0;};
inline TableDeal table_deal(std::uint64_t seed,int leader){
    if(leader<0||leader>=seats)throw std::invalid_argument("invalid leader");
    std::array<int,deck> ids;std::iota(ids.begin(),ids.end(),0);
    std::mt19937_64 rng(seed);std::shuffle(ids.begin(),ids.end(),rng);
    TableDeal d;d.leader=leader;
    for(int i=0;i<30;++i){int seat=i%seats;d.hands[seat]|=bit(ids[i]);if(seat==0)d.own_order.push_back(ids[i]);}
    for(int i=30;i<32;++i){d.talon|=bit(ids[i]);d.own_order.push_back(ids[i]);}
    return d;
}
inline Position table_contract(const TableDeal& d,int mode,Mask discard){
    if(mode<0||mode>5||std::popcount(discard)!=2||(discard&~(d.hands[0]|d.talon)))throw std::invalid_argument("invalid contract/discard");
    Position p;p.hand=d.hands;p.hand[0]=(p.hand[0]|d.talon)&~discard;p.leader=d.leader;p.trump=std::min(mode,no_trump);p.misere=mode==5;validate(p);return p;
}
struct TableReplay {
    Position p;std::array<int,seats> tricks{};std::array<Mask,seats> forbidden{};Mask available=~Mask{0};
    std::vector<int> last;int last_leader=-1,last_winner=-1;
};
inline TableReplay table_replay(Position initial,Mask talon,const std::vector<int>& history){
    TableReplay r;r.p=initial;
    for(int i=0;i<seats;++i)if(i!=initial.declarer)r.forbidden[i]=talon;
    for(int c:history){
        int who=r.p.next();
        auto q=play(r.p,c).first;
        if(!r.p.table.empty()&&c/ranks!=r.p.table[0]/ranks){
            r.forbidden[who]|=Mask{255}<<((r.p.table[0]/ranks)*ranks);
            if(r.p.trump!=no_trump&&c/ranks!=r.p.trump)r.forbidden[who]|=Mask{255}<<(r.p.trump*ranks);
        }
        if(r.p.table.size()==2){r.last=r.p.table;r.last.push_back(c);r.last_leader=r.p.leader;r.last_winner=q.leader;++r.tricks[q.leader];}
        r.available&=~bit(c);r.p=std::move(q);
    }return r;
}
inline InformationSet table_information(const TableReplay& r,Mask discard,bool exposed){
    const auto& p=r.p;InformationSet x;x.observer=p.next();x.leader=p.leader;x.declarer=p.declarer;x.trump=p.trump;x.misere=p.misere;x.own=p.hand[x.observer];x.unseen=r.available&~x.own;
    if(x.observer==p.declarer)x.unseen&=~discard;
    x.table=p.table;x.forbidden=r.forbidden;
    for(int i=0;i<seats;++i)x.remaining[i]=std::popcount(p.hand[i]);
    if(exposed){std::array<Mask,seats> shown{};for(int i=0;i<seats;++i)if(i!=p.declarer)shown[i]=p.hand[i];constrain_exposed_defenders(x,shown);}
    return x;
}
// Explicit perfect-information training only. This projection must never
// be used in a competitive or closed-card policy.
inline InformationSet open_training_information(const TableReplay& r,Mask discard){
    auto x=table_information(r,discard,false);
    const auto& p=r.p;
    x.unseen=(p.hand[0]|p.hand[1]|p.hand[2])&~x.own;
    for(int i=0;i<seats;++i)if(i!=x.observer)x.forbidden[i]|=~p.hand[i];
    return x;
}
}
