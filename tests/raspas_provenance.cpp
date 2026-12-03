#include "raspas_provenance.hpp"
#include <iostream>
using namespace pref;
namespace rr=raspas_public;namespace c=competitive;
int main(){try{
 std::mt19937_64 dr(0xd738ec61b9ULL),ar(0x651390be1ULL);
 unsigned states=0,forced=0,heuristic=0,sampled=0,exact=0,redacted=0;
 for(unsigned k=0;k<300;k++){
    auto deal=table_deal(dr(),(k/3)%3);auto cv=static_cast<c::Convention>(k%3);
    rr::View v;std::vector<int> hist;auto r=rr::replay(deal,cv,hist,v);
    while(r.played<30){
        auto seed=rr::decision_seed(ar(),r.played);auto h=rr::decide(v,false,32,seed,true),a=rr::decide(v,true,32,seed,false),b=rr::decide(v,true,32,seed,true);
        rr::require(a.result==b.result&&a.origin==b.origin&&a.result==rr::choose(v,32,seed),"hint/autoplay parity");
        rr::require(h.result.card==c::raspas_greedy(rr::actor_turn(v))&&h.evidence.rows.empty(),"heuristic parity");
        rr::require(a.evidence.rows.empty()&&b.evidence.rows.size()==b.origin.evaluated,"capture scope");
        if(std::has_single_bit(rr::legal(v))){rr::require(a.origin.kind==rr::DecisionKind::Forced&&h.origin.kind==rr::DecisionKind::Forced&&!a.origin.evaluated,"forced");++forced;}
        else{
            rr::require(h.origin.kind==rr::DecisionKind::Heuristic&&!h.origin.support&&!h.origin.evaluated,"heuristic");++heuristic;
            rr::require(a.origin.support==rr::Sampler(v).count(),"support");
            if(a.result.exact){rr::require(a.origin.kind==rr::DecisionKind::Exhaustive&&a.origin.support==a.origin.evaluated,"exhaustive");++exact;}
            else{rr::require(a.origin.kind==rr::DecisionKind::Sampled&&a.origin.support>a.origin.evaluated,"sampled");++sampled;}
        }
        for(int p=0;p<3;p++){
            auto z=rr::visible_provenance(v,b,p);
            rr::require(z==(p==v.actor()?b.origin:rr::Provenance{}),"viewer boundary");
            if(p!=v.actor())++redacted;
        }
        rr::require(rr::provenance(v,rr::Result{},true)==rr::Provenance{},"no decision");
        auto alt=rr::Sampler(v);auto w=alt.at(alt.count()-1);
        auto alternate=rr::public_view(w,v.seen,v.voids);
        rr::require(rr::decide(alternate,true,32,seed,true).evidence==b.evidence,"hidden invariance");
        ++states;hist.push_back(a.result.card);r=rr::replay(deal,cv,hist,v);
    }
 }
 rr::require(forced&&heuristic&&sampled&&exact,"all provenance types exercised");
 std::cout<<"positions="<<states<<" forced="<<forced<<" heuristic="<<heuristic<<" sampled="<<sampled<<" exhaustive="<<exact<<" redacted="<<redacted<<'\n';
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
