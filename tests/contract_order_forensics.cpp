#include "contract_order.hpp"
#include "training.hpp"
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <numeric>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
struct Fixture{int fresh,id;};
struct Seeds{std::uint64_t deal,analysis,play;};
Seeds seeds(Fixture f){
    std::mt19937_64 dr(f.fresh?202612040801ULL:202612040701ULL),
        ar(f.fresh?202612040811ULL:202612040711ULL),pr(202612040821ULL+f.fresh);
    Seeds s{};for(int i=0;i<=f.id;++i)s={dr(),ar(),pr()};return s;
}
c::Auction auction(const TableDeal& d){
    c::Auction a(d.leader);
    while(!a.finished){int b=c::bid_bot(a,d.hands[a.turn]);check(a.allowed(b),"invalid bid");a.say(b);}
    return a;
}
void hist(const std::array<unsigned,11>& h){for(auto x:h)std::cout<<x<<",";}
std::int64_t utility(const TrainingEstimate& e,int bid,c::Convention co){
    std::int64_t s=0;for(int t=0;t<=10;++t)s+=std::int64_t(e.histogram[t])*c::single_whist_score3(bid,t,co);return s;
}
unsigned made(const TrainingEstimate& e,int bid){
    unsigned n=0;for(int t=c::level(bid);t<=10;++t)n+=e.histogram[t];return n;
}
// Diagnostic objectives, not production recommendations. Decisions consume
// only InformationSet, public contract/convention and independent seed.
int choose(const InformationSet& x,const WorldEstimate& e,int taken,int bid,c::Convention co,int policy){
    if(policy<2)return select_move(x,e.estimates,policy?DecisionPolicy::Mean:DecisionPolicy::Vote,taken);
    check(!e.estimates.empty(),"no estimates");
    bool max=x.observer==x.declarer;
    auto best=e.estimates.front();
    for(auto& k:e.estimates){
        auto a=utility(k,bid,co),b=utility(best,bid,co);
        if(policy==3&&made(k,bid)!=made(best,bid)){
            if(max?made(k,bid)>made(best,bid):made(k,bid)<made(best,bid))best=k;
        }else if(max?a>b:a<b)best=k;
    }
    return best.card;
}
struct Result{int dd=0,tricks=0,score3=0,decl_loss=0,def_loss=0,objective_diff=0;};
Result replay(const TableDeal& d,const c::Auction& a,c::ContractOrder o,c::Convention co,
    std::uint64_t seed,unsigned budget,int policy,Fixture f,const char* arm,bool trace){
    auto initial=c::contract(d,a.owner,o.bid,o.discard);
    Result r;r.dd=optimized(initial);std::vector<int> path;std::mt19937_64 rng(seed);
    for(int ply=0;ply<30;++ply){
        auto table=table_replay(initial,d.talon,path);const auto& p=table.p;int actor=p.next();
        auto x=table_information(table,o.discard,false);auto key=rng();
        Mask moves=legal(p);int card;
        if(std::has_single_bit(moves))card=std::countr_zero(moves);
        else{
            auto e=world_estimates(x,budget,key,table.tricks[a.owner],true);
            card=choose(x,e,table.tricks[a.owner],o.bid,co,policy);
            int score_card=choose(x,e,table.tricks[a.owner],o.bid,co,2);
            int make_card=choose(x,e,table.tricks[a.owner],o.bid,co,3);
            // DD regret is retrospective and never enters policy.
            auto values=evaluate(p);int best=actor==a.owner?0:10,actual=-1;
            for(auto v:values){best=actor==a.owner?std::max(best,v.tricks):std::min(best,v.tricks);if(v.card==card)actual=v.tricks;}
            check(actual>=0,"missing chosen move");
            int regret=actor==a.owner?best-actual:actual-best;
            if(actor==a.owner)r.decl_loss+=regret;else r.def_loss+=regret;
            r.objective_diff+=card!=score_card;
            if(trace&&(regret||card!=score_card||card!=make_card)){
                std::cout<<"MOVE fresh="<<f.fresh<<" id="<<f.id<<" co="<<int(co)<<" arm="<<arm<<" policy="<<policy<<" budget="<<budget<<" ply="<<ply
                  <<" actor="<<actor<<" declarer="<<a.owner<<" taken="<<table.tricks[a.owner]<<" chosen="<<card<<" score_choice="<<score_card<<" make_choice="<<make_card<<" dd_regret="<<regret<<" worlds="<<e.worlds<<" own="<<x.own<<" unseen="<<x.unseen<<" table=";
                for(int k:x.table)std::cout<<k<<",";std::cout<<" options=";
                for(auto& k:e.estimates){
                    auto it=std::find_if(values.begin(),values.end(),[&](Move v){return v.card==k.card;});
                    check(it!=values.end(),"move missing DD diagnostic");
                    std::cout<<k.card<<":"<<k.votes<<":"<<k.mean<<":"<<made(k,o.bid)<<":"<<utility(k,o.bid,co)<<":"<<it->tricks<<";";
                }std::cout<<std::endl;
            }
        }
        check(moves&bit(card),"illegal chosen card");path.push_back(card);
    }
    auto final=table_replay(initial,d.talon,path);
    r.tricks=final.tricks[a.owner];r.score3=c::single_whist_score3(o.bid,r.tricks,co);
    check(r.tricks==r.dd+r.def_loss-r.decl_loss,"DD regret accounting mismatch");
    std::cout<<"PLAY fresh="<<f.fresh<<" id="<<f.id<<" co="<<int(co)<<" arm="<<arm<<" policy="<<policy<<" budget="<<budget
      <<" bid="<<o.bid<<" discard="<<o.discard<<" dd="<<r.dd<<" tricks="<<r.tricks<<" score3="<<r.score3
      <<" decl_regret="<<r.decl_loss<<" def_regret="<<r.def_loss<<" score_disagreements="<<r.objective_diff<<" path=";
    for(int k:path)std::cout<<k<<",";std::cout<<std::endl;return r;
}
int main(){
    std::cout<<std::setprecision(12);
    constexpr Fixture fixtures[]={{0,55},{0,59},{0,48},{1,15}};
    const c::OrderConfig cfg{32,512,.05,4,128};
    for(auto f:fixtures){
        auto s=seeds(f);auto d=table_deal(s.deal,f.id%3);auto a=auction(d);
        check(a.owner>=0&&a.high!=c::misere_bid,"fixture no longer ordinary");
        for(int ci=0;ci<3;++ci){
            auto co=static_cast<c::Convention>(ci);
            c::ContractOrderView v{d.hands[a.owner]|d.talon,a,co};
            auto search=c::search_order(v,cfg,s.analysis);
            std::cout<<"FIXTURE fresh="<<f.fresh<<" id="<<f.id<<" co="<<ci<<" deal="<<s.deal<<" leader="<<d.leader<<" owner="<<a.owner
              <<" own10="<<d.hands[a.owner]<<" talon="<<d.talon<<" twelve="<<v.twelve<<" old="<<search.baseline.bid<<" chosen="<<search.chosen.bid
              <<" discard_old="<<search.baseline.discard<<" discard_new="<<search.chosen.discard<<" lcb3="<<search.confirmation_lcb3<<std::endl;
            if(f.id==55){
                check(search.chosen.bid==c::rank(10,2),"original ten-diamond selection not reproduced");
                check(search.chosen.discard==(bit(2)|bit(26)),"original discard not reproduced");
                std::vector<c::ContractOrder> orders;
                for(int b=0;b<=c::last_bid;++b)if(a.contract_allowed(b)&&c::mode(b)==c::mode(search.chosen.bid))orders.push_back({b,search.chosen.discard});
                // Recreate exact discovery and confirmation streams used by
                // frozen selector, plus a separate larger holdout for fixed orders.
                std::mt19937_64 sr(s.analysis);auto ds=sr(),cs=sr();
                auto discovery=c::evaluate_orders(v,orders,cfg.discovery,ds);
                auto confirmation=c::evaluate_orders(v,orders,cfg.confirmation,cs);
                auto holdout=c::evaluate_orders(v,orders,2048,202612040901ULL);
                for(unsigned i=0;i<orders.size();++i){
                    std::cout<<"LEVEL co="<<ci<<" bid="<<orders[i].bid<<" discovery3="<<discovery[i].score3
                      <<" confirmation3="<<confirmation[i].score3<<" holdout3="<<holdout[i].score3<<" discovery_hist=";hist(discovery[i].histogram);
                    std::cout<<" confirmation_hist=";hist(confirmation[i].histogram);std::cout<<" holdout_hist=";hist(holdout[i].histogram);std::cout<<std::endl;
                }
                auto nine=c::ContractOrder{c::rank(9,2),search.chosen.discard};
                auto q=c::confirm_orders(v,search.chosen,nine,{32,2048,.05,4,128},202612040902ULL,202612040903ULL);
                std::cout<<"TEN_VS_NINE co="<<ci<<" mean3="<<q.uniform.mean<<" lcb3="<<q.bernstein<<" audit_mean3="<<q.weighted_audit_mean
                  <<" downside="<<q.weighted_audit_downside<<" accepted="<<q.accepted<<std::endl;
                auto rev=c::confirm_orders(v,nine,search.chosen,{32,2048,.05,4,128},202612040902ULL,202612040903ULL);
                std::cout<<"NINE_VS_TEN co="<<ci<<" mean3="<<rev.uniform.mean<<" lcb3="<<rev.bernstein<<" accepted="<<rev.accepted<<std::endl;
            }
            // Reproduce recorded paths for both existing policies. Diagnostics
            // use the SAME actor-local samples, not actual DD in selection.
            for(int policy=0;policy<2;++policy){
                unsigned budget=policy?32:16;
                replay(d,a,search.baseline,co,s.play,budget,policy,f,"old",ci==0);
                replay(d,a,search.chosen,co,s.play,budget,policy,f,"new",ci==0);
            }
            // Controlled sensitivity at fixed 32 budget: financial objective
            // and lexicographic contract fulfilment (both arms, all actors).
            // Cooperative defensive objective is conditional declarer loss,
            // not optimal individual whist strategy.
            for(int policy=2;policy<=3;++policy){
                replay(d,a,search.baseline,co,s.play,32,policy,f,"old",ci==0);
                replay(d,a,search.chosen,co,s.play,32,policy,f,"new",ci==0);
            }
            if(f.id==55){
                auto nine=c::ContractOrder{c::rank(9,2),search.chosen.discard};
                for(int policy=0;policy<=3;++policy)
                    replay(d,a,nine,co,s.play,policy==0?16:32,policy,f,"nine",false);
            }
        }
    }
    std::cout<<"P0.4c FORENSICS COMPLETE"<<std::endl;
}
