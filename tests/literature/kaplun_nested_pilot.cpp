#include "kaplun_passout_cases.hpp"
#include "raspas_nested.hpp"
#include <iostream>
using namespace kaplun_passouts;
namespace rn=raspas_nested;
int main(){try{
    std::cout<<"case,played,cap,support,worlds,baseline,nested,baseline_reference,nested_reference,candidate,baseline_sum,nested_sum\n";
    unsigned included=0,excluded=0;
    for(const auto& q:cases){
        rr::View v;rr::replay(deal(q),c::Convention::Sochi,seq(q.history),v);
        if(v.played<15){++excluded;continue;}
        ++included;rr::require(rr::Sampler(v).count()==q.support,"fixture support");
        auto base=rr::choose(v,512,20261203);auto refs=mask(q.reference);
        for(unsigned cap:{8u,32u}){
            rn::Metrics m;auto n=rn::choose(v,512,20261203,cap,m);
            rr::require(n.support==base.support&&n.worlds==base.worlds&&n.exact==base.exact,"root allocation parity");
            for(Mask moves=rr::legal(v);moves;moves&=moves-1){
                int card=std::countr_zero(moves);
                std::cout<<q.id<<','<<v.played<<','<<cap<<','<<n.support<<','<<n.worlds<<','<<name(base.card)<<','<<name(n.card)<<','<<bool(refs&bit(base.card))<<','<<bool(refs&bit(n.card))<<','<<name(card)<<','<<base.sums[card]<<','<<n.sums[card]<<'\n';
            }
        }
    }
    std::cerr<<"late_cases="<<included<<" outside_pilot_scope="<<excluded<<" diagnostic_only=true\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
