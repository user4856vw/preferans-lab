#include "kaplun_passout_cases.hpp"
#include "raspas_card_counting.hpp"
#include <set>
#include <iostream>
using namespace kaplun_passouts;
int main(){try{
 unsigned positions=0;std::uint64_t worlds=0,vectors=0;
 std::cout<<"case,actor,played,support,candidate,reference,exhaustive_greedy_sum,actual_greedy_own,baseline_choice,runtime_choice,runtime_worlds,runtime_exhaustive\n";
 for(const auto& q:cases){
    auto d=deal(q);rr::View v;auto actual=rr::replay(d,c::Convention::Sochi,seq(q.history),v);
    rr::Sampler s(v);auto counts=rr::count_cards(v);rr::require(s.count()==q.support&&counts.support==q.support,"support");
    Mask moves=rr::legal(v),refs=mask(q.reference);rr::require((refs&moves)==refs,"reference illegal");
    auto e=rr::outcomes(v,512,20261203,1);
    rr::require(e.decision==rr::choose(v,512,20261203,1),"capture parity");
    rr::require(e==rr::outcomes(v,512,20261203,4),"worker parity");
    std::array<std::array<std::uint64_t,32>,4> ownership{};
    std::array<std::array<rr::CardCounting::Range,4>,3> ranges;
    for(auto& a:ranges)for(auto& x:a)x={9,0};
    std::array<unsigned,32> sums{},actuals{};
    std::set<std::array<Mask,3>> allocations;unsigned true_count=0;
    for(unsigned i=0;i<q.support;i++){
      auto w=s.at(i);rr::require(rr::public_view(w,v.seen,v.voids)==v,"public view");
      allocations.insert(w.p.hand);bool real=w.p.hand==actual.p.hand;true_count+=real;
      for(int p=0;p<4;p++){
        Mask cards=p<3?w.p.hand[p]:(bit(w.talon[0])|bit(w.talon[1]));
        for(Mask m=cards;m;m&=m-1)++ownership[p][std::countr_zero(m)];
        if(p<3)for(int z=0;z<4;z++){unsigned n=std::popcount(cards&(Mask(255)<<(8*z)));auto& r=ranges[p][z];r.min=std::min(r.min,n);r.max=std::max(r.max,n);}
      }
      for(Mask m=moves;m;m&=m-1){
        int card=std::countr_zero(m);rr::PublicSimulation sim(w,v);sim.play(card);
        while(!sim.done())sim.play(c::raspas_greedy(sim.turn()));
        auto t=sim.totals();rr::require(t[0]+t[1]+t[2]==10,"trick conservation");
        sums[card]+=t[v.actor()];if(real)actuals[card]=t[v.actor()];
        if(e.decision.exact)for(int p=0;p<3;p++)rr::require(e.rows[i][card][p]==t[p],"paired outcome mismatch");
        ++vectors;
      }
    }
    rr::require(allocations.size()==q.support&&true_count==1&&ownership==counts.ownership&&ranges==counts.suits,"allocation invariants");
    int best=c::raspas_greedy(rr::actor_turn(v));
    for(Mask m=moves;m;m&=m-1){int card=std::countr_zero(m);if(sums[card]<sums[best])best=card;}
    if(e.decision.exact)rr::require(e.decision.sums==sums&&e.decision.card==best,"exact baseline mismatch");
    for(Mask m=moves;m;m&=m-1){
      int card=std::countr_zero(m);
      std::cout<<q.id<<','<<v.actor()<<','<<v.played<<','<<q.support<<','<<name(card)<<','<<bool(refs&bit(card))<<','<<sums[card]<<','<<actuals[card]<<','<<name(best)<<','<<name(e.decision.card)<<','<<e.decision.worlds<<','<<e.decision.exact<<'\n';
    }
    ++positions;worlds+=q.support;
 }
 std::cerr<<"principal_positions="<<positions<<" exhaustive_allocations="<<worlds<<" candidate_world_vectors="<<vectors<<" mechanical_checks=passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
