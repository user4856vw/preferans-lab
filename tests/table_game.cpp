#include "table_game.hpp"
#include "training.hpp"
#include "competitive.hpp"
#include <iostream>
using namespace pref;
void check(bool b){if(!b)throw std::runtime_error("table regression");}
int main(){
    for(int mode=0;mode<6;++mode)for(int leader=0;leader<3;++leader){
        auto d=table_deal(42,leader);check(std::popcount(d.talon)==2&&d.own_order.size()==12);
        check((d.hands[0]|d.hands[1]|d.hands[2]|d.talon)==~Mask{0});
        auto p=table_contract(d,mode,d.talon);
        bool rejected=false;try{table_contract(d,mode,bit(std::countr_zero(d.hands[1]))|bit(std::countr_zero(d.talon)));}catch(const std::invalid_argument&){rejected=true;}check(rejected);
        std::vector<int> path;
        while(legal(p)){
            auto r=table_replay(table_contract(d,mode,d.talon),d.talon,path);check(r.p.hand==p.hand&&r.p.table==p.table);
            bool exposed=mode==5&&misere_exposed(true,leader,0,path.size());
            auto x=table_information(r,d.talon,exposed);std::mt19937_64 rng(99);
            auto world=sample(x,rng);check(world.hand[x.observer]==p.hand[x.observer]);
            if(exposed)check(world.hand[1]==p.hand[1]&&world.hand[2]==p.hand[2]);
            auto exact=open_training_information(r,d.talon);
            PreparedSampler known(exact);
            check(known.world_count()==1&&known.at(0).hand==p.hand);
            if(path.size()>=24){
                auto estimates=world_estimates(exact,1,123,r.tricks[0],true);
                auto oracle=evaluate(p);check(estimates.exact&&estimates.worlds==1&&estimates.estimates.size()==oracle.size());
                for(unsigned i=0;i<oracle.size();++i)check(estimates.estimates[i].card==oracle[i].card&&estimates.estimates[i].mean==r.tricks[0]+oracle[i].tricks);
            }
            int c=std::countr_zero(legal(p));path.push_back(c);p=play(p,c).first;
        }
        auto end=table_replay(table_contract(d,mode,d.talon),d.talon,path);check(path.size()==30&&end.tricks[0]+end.tricks[1]+end.tricks[2]==10&&end.last.size()==3);
    }
    // A seat-zero defender must see only their own holding in closed play.
    // Open training with the same auction can use the actual opponent deal.
    auto deal=table_deal(42,0);
    auto live=competitive::contract(deal,1,0,deal.talon);
    auto alternate=live;
    std::swap(alternate.hand[1],alternate.hand[2]);
    auto first=table_replay(live,deal.talon,{});
    auto other=table_replay(alternate,deal.talon,{});
    auto closed=table_information(first,deal.talon,false);
    auto closedAlternate=table_information(other,deal.talon,false);
    check(closed.observer==0&&closed.declarer==1&&closed.unseen==closedAlternate.unseen&&
        closed.own==closedAlternate.own&&closed.forbidden==closedAlternate.forbidden&&closed.remaining==closedAlternate.remaining);
    auto exact=PreparedSampler(open_training_information(first,deal.talon));
    auto exactAlternate=PreparedSampler(open_training_information(other,deal.talon));
    check(exact.world_count()==1&&exact.at(0).hand==live.hand);
    check(exactAlternate.world_count()==1&&exactAlternate.at(0).hand==alternate.hand);
    std::cout<<"Table contract, discard, replay and information tests passed\n";
}
