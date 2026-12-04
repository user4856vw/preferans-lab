#include "contract_order.hpp"
#include <iostream>
#include <numeric>
#include <chrono>
#include <type_traits>
#include <set>
using namespace pref;
using namespace pref::competitive;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
Mask cards(std::initializer_list<const char*> names){
    Mask m=0;for(auto s:names){auto u=std::string("SHDC").find(s[0]),r=std::string("AKQJT987").find(s[1]);check(u<4&&r<8,"card");auto b=bit(8*u+r);check(!(m&b),"duplicate");m|=b;}return m;
}
Auction auction(int first,int owner,int minimum=0){
    Auction a(first,minimum);while(a.turn!=owner)a.say(pass);a.say(minimum);while(!a.finished)a.say(pass);return a;
}
void verify(const ContractOrderView& v,const OrderSearch& r,unsigned n){
    unsigned legal=0;std::set<int> modes;
    for(int b=0;b<=last_bid;++b)if(v.auction.contract_allowed(b)){++legal;modes.insert(mode(b));}
    check(r.candidates.size()==66*legal,"all legal orders");
    check(r.dd_requests==66*modes.size()*n,"deduplicated level evaluations");
    check(r.best.score3>=r.baseline.score3,"paired selection below baseline");
    for(auto e:r.candidates){check(v.auction.contract_allowed(e.order.bid),"illegal candidate");
        check(std::popcount(e.order.discard)==2&&!(e.order.discard&~v.twelve),"illegal discard");
        check(std::accumulate(e.histogram.begin(),e.histogram.end(),0u)==n,"histogram count");
    }
}
void report(const char* label,const ContractOrderView& v,const OrderSearch& r,unsigned holdout){
    auto test=evaluate_orders(v,{r.baseline.order,r.best.order},holdout,202612040419ULL);
    std::cout<<label<<" leader="<<v.auction.first<<" declarer="<<v.auction.owner<<" convention="<<int(v.convention)
      <<" old="<<r.baseline.order.bid<<" new="<<r.best.order.bid<<" discard_old="<<r.baseline.order.discard<<" discard_new="<<r.best.order.discard
      <<" worlds="<<r.worlds<<" dd="<<r.dd_requests<<" training_score3_old="<<r.baseline.score3<<" training_score3_new="<<r.best.score3
      <<" holdout_worlds="<<holdout<<" holdout_score3_old="<<test[0].score3<<" holdout_score3_new="<<test[1].score3<<std::endl;
}
int main(){
    static_assert(!std::is_constructible_v<ContractOrderView,TableDeal>);
    for(auto c:{Convention::Sochi,Convention::Rostov,Convention::Leningrad}){
        check(single_whist_score3(rank(8,0),7,c)<single_whist_score3(rank(8,0),8,c),"contract penalty");
        check(single_whist_score3(rank(8,0),8,c)==single_whist_score3(rank(8,3),8,c),"same-level financial parity");
    }
    // AK-B-004: twelve known after receiving the two cards; the source
    // does not identify which two were the original talon.
    Mask kaplun=cards({"SA","SK","SJ","S8","S7","CA","CK","C8","C7","DA","H8","H7"});
    auto start=std::chrono::steady_clock::now();
    for(int first:{0,1}){
        ContractOrderView v{kaplun,auction(first,0),Convention::Sochi};
        auto r=search_order(v,8,202612040404ULL);verify(v,r,8);report("AK-B-004",v,r,32);
        if(first==0){
            // Swapping the real defenders' holdings changes no input to
            // the actor-local boundary. Verify deterministic equivalence
            // for the selected two candidates with a second seed.
            TableDeal d;d.leader=first;d.hands[0]=kaplun&~cards({"H8","H7"});d.talon=cards({"H8","H7"});
            Mask rest=~kaplun;for(int i=0;i<10;++i){Mask b=bit(std::countr_zero(rest));d.hands[1]|=b;rest^=b;}d.hands[2]=rest;
            auto view=[&](const TableDeal& deal){return ContractOrderView{deal.hands[0]|deal.talon,v.auction,v.convention};};
            auto x=evaluate_orders(view(d),{r.best.order,r.baseline.order},4,42);
            std::swap(d.hands[1],d.hands[2]);auto y=evaluate_orders(view(d),{r.best.order,r.baseline.order},4,42);
            check(x==y,"concealed-hand swap altered evaluation");
        }
    }
    // A structural upgrade fixture: all clubs plus the top four spades,
    // own lead. Ten guaranteed in clubs after a suitable discard.
    Mask strong=cards({"CA","CK","CQ","CJ","CT","C9","C8","C7","SA","SK","SQ","SJ"});
    ContractOrderView v{strong,auction(0,0),Convention::Sochi};
    auto r=search_order(v,2,202612040405ULL);verify(v,r,2);
    check(level(r.best.order.bid)==10,"missed guaranteed upgrade");
    report("UPGRADE",v,r,4);
    // At a high auction floor: no illegal downgrade or conversion to misere.
    Auction high(0);high.finished=true;high.owner=0;high.high=rank(10,4);
    ContractOrderView only{strong,high,Convention::Sochi};
    auto q=search_order(only,2,17);verify(only,q,2);
    check(q.best.order.bid==high.high,"changed only permissible contract");
    bool rejected=false;try{evaluate_orders(only,{{rank(6,0),q.best.order.discard}},1,1);}catch(const std::invalid_argument&){rejected=true;}
    check(rejected,"accepted below auction floor");
    std::cout<<"CONTRACT ORDER P0 CORE VERIFIED elapsed_ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()<<std::endl;
}
