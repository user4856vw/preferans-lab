#include "pickup_advice.hpp"
#include "competitive.hpp"
#include <algorithm>
#include <bit>
#include <iostream>
#include <numeric>
#include <set>
#include <stdexcept>
using namespace pref;
namespace c=competitive;
void require(bool b,const char* s){if(!b)throw std::runtime_error(s);}
void verify(const pickup::Request& r,const pickup::Result& x,unsigned n,unsigned pairs){
    require(x.worlds==n&&x.legal_discards==pairs&&x.candidate_keys==x.rows.size(),"census");
    require(x.dd_requests<=x.candidate_keys*n,"DD budget");
    std::set<std::pair<int,Mask>> keys;std::set<int> modes;
    for(int b=0;b<=25;++b)if(r.allowed&bit(b))modes.insert(c::mode(b));
    std::set<int> observed;
    for(auto& row:x.rows){
        require(std::popcount(row.discard)==2&&!(row.discard&~r.twelve)&&
            (row.discard&r.required)==r.required,"discard legality");
        require(modes.contains(row.mode)&&keys.emplace(row.mode,row.discard).second,"mode/duplicate");
        observed.insert(row.mode);
        require(std::accumulate(row.histogram.begin(),row.histogram.end(),0u)==n,"mass");
    }
    require(modes==observed,"missing permitted denomination");
}
// PF-STRATEGY-001: first physical Xiaomi deal after run #118 (0.4.6).
// Only actor-local twelve, auction floor, first seat and analysis seed are
// passed to the advisor. Full revealed hands are used solely for retrospective
// validation of the recorded 30-card line, not as strategic input.
void first_xiaomi_deal(){
    TableDeal deal;deal.hands={51415852u,1690632386u,2552894481u};
    deal.talon=24576u;deal.leader=1;const Mask discard=12u;
    const auto auction=c::replay_auction(1,{-1,-1,0});
    require(auction.finished&&auction.owner==0,"PF-STRATEGY-001 auction");
    Mask allowed=0;for(int b=0;b<=25;++b)if(auction.contract_allowed(b))allowed|=bit(b);
    const Mask twelve=deal.hands[0]|deal.talon;
    const auto seed=4532525850140859205ULL;
    pickup::Request old{twelve,0,allowed,deal.leader,seed,pickup::Policy::RiskFirstV1};
    auto legacy=pickup::choose_contract(old,8);
    require(legacy.bid==c::rank(6,1)&&legacy.discard==discard&&legacy.successes==8,
        "PF-STRATEGY-001 legacy replay differs");
    pickup::Request request{twelve,0,allowed,deal.leader,seed,pickup::Policy::SuccessThenLevelV2};
    pickup::Search search(request);
    pickup::Result previous;
    for(unsigned n:{8u,32u,128u}){
        auto result=search.advance(n);verify(request,result,n,66);
        require(result.unique_worlds==n,"PF-STRATEGY-001 duplicate sampled allocation");
        auto choice=pickup::recommend_contract(request,result);
        require(choice.bid==c::rank(8,1)&&choice.discard==discard&&choice.successes==int(n),
            "PF-STRATEGY-001: expected 8 hearts with original discard");
        if(previous.worlds)for(unsigned i=0;i<previous.rows.size();++i)
            for(unsigned k=0;k<=10;++k)require(result.rows[i].histogram[k]>=previous.rows[i].histogram[k],"v2 prefix lost");
        previous=result;
        auto fixed=request;fixed.required=discard;
        pickup::Search confirm(fixed);auto declared=confirm.advance(n);verify(fixed,declared,n,1);
        auto declaration=pickup::recommend_contract(fixed,declared);
        require(declaration.bid==choice.bid&&declaration.discard==choice.discard&&declaration.successes==choice.successes,
            "PF-STRATEGY-001 declaration disagrees with pickup");
    }
    pickup::Search independent(request);
    require(independent.advance(128)==previous,"PF-STRATEGY-001 direct vs cumulative");
    auto p=c::contract(deal,0,c::rank(8,1),discard);
    require(optimized_uncached(p)==8,"PF-STRATEGY-001 revealed double-dummy value");
    const std::vector<int> play{26,27,24,8,22,12,9,23,10,5,6,4,0,11,1,13,7,21,14,29,31,15,18,28,25,30,17,20,16,19};
    auto terminal=table_replay(p,deal.talon,play);
    require(terminal.tricks==std::array<int,3>{8,1,1},"PF-STRATEGY-001 recorded replay");
    require(!(terminal.p.hand[0]|terminal.p.hand[1]|terminal.p.hand[2]),"PF-STRATEGY-001 terminal");
    // Pure selector tests isolate policy from random draw luck.
    auto fixed=request;fixed.required=discard;fixed.allowed=bit(c::rank(6,1))|bit(c::rank(7,1))|bit(c::rank(8,1));
    pickup::Result synthetic;synthetic.worlds=32;synthetic.unique_worlds=32;
    pickup::Row row;row.mode=1;row.discard=discard;row.histogram[7]=1;row.histogram[8]=31;synthetic.rows={row};
    require(pickup::recommend_contract(fixed,synthetic).bid==c::rank(7,1),"higher level must not override a success-count deficit");
    synthetic.rows[0].histogram[7]=0;synthetic.rows[0].histogram[8]=32;
    require(pickup::recommend_contract(fixed,synthetic).bid==c::rank(8,1),"equal success must choose higher");
    fixed.allowed=bit(c::rank(6,1));require(pickup::recommend_contract(fixed,synthetic).bid==c::rank(6,1),"fixed contract respected");
    fixed.allowed=bit(c::misere_bid);synthetic.rows[0].mode=5;synthetic.rows[0].histogram={};synthetic.rows[0].histogram[0]=32;
    require(pickup::recommend_contract(fixed,synthetic).bid==c::misere_bid,"misere objective retained");
    std::cout<<"PF-STRATEGY-001: captured 6H->8H; budgets 8/32/128 distinct; fixed declaration; recorded 8/1/1; success priority and misere PASS\n";
}
int main(){
    first_xiaomi_deal();
    // Strong deterministic closed holding, but no actual concealed allocation
    // is passed to the production API.
    Mask twelve=0;for(int i:{0,1,2,3,4,5,8,9,10,16,17,24})twelve|=bit(i);
    Mask ordinary=((bit(26))-1)&~bit(c::misere_bid);
    pickup::Request r{twelve,0,ordinary,0,424242};
    pickup::Search a(r);auto p=a.advance(1);verify(r,p,1,66);
    auto q=a.advance(2);verify(r,q,2,66);
    for(unsigned i=0;i<p.rows.size();++i)
        for(unsigned j=0;j<=10;++j)require(q.rows[i].histogram[j]>=p.rows[i].histogram[j],"prefix lost");
    pickup::Search b(r);require(q==b.advance(2),"cumulative vs direct");
    // Advice and execution get their choice from the very rows shown to the player.
    auto recommendation=pickup::recommend_contract(r,q);
    auto bot=pickup::choose_contract(r,2);
    require(recommendation.bid==bot.bid&&recommendation.discard==bot.discard&&
        recommendation.successes==bot.successes&&recommendation.merit==bot.merit,"advisor/bot policy divergence");
    auto row=std::find_if(q.rows.begin(),q.rows.end(),[&](const pickup::Row& candidate){
        return candidate.discard==recommendation.discard&&candidate.mode==c::mode(recommendation.bid);
    });
    require(row!=q.rows.end(),"recommended pair and denomination were not evaluated together");
    require(std::accumulate(row->histogram.begin()+c::level(recommendation.bid),row->histogram.end(),0u)==
        unsigned(recommendation.successes),"recommendation does not match displayed evidence");
    // All possible legal contract floors, including ten NT, and the
    // fixed-choice path; no assumption that all five modes remain legal.
    for(int floor:{0,5,14,16,24,25}){
        Mask fixed=bit(4)|bit(5);
        pickup::Request v{twelve,fixed,ordinary&(~Mask{0}<<floor),0,123};
        pickup::Search s(v);auto x=s.advance(1);verify(v,x,1,1);
        for(auto& row:x.rows)require(row.discard==fixed,"confirmed discard changed");
    }
    pickup::Request partial{twelve,bit(5),bit(25),1,123};
    pickup::Search s(partial);auto partialResult=s.advance(1);verify(partial,partialResult,1,11);
    auto requiredChoice=pickup::recommend_contract(partial,partialResult);
    require(requiredChoice.bid==25&&(requiredChoice.discard&partial.required)==partial.required,"partial discard not honored");
    pickup::Request misere{twelve,0,bit(c::misere_bid),0,17};
    pickup::Search m(misere);verify(misere,m.advance(1),1,66);
    // Compare fixed-discard histogram to independently constructed common
    // world draw and exact solver, for ordinary and misere separately.
    for(int bid:{0,15,25}){
        pickup::Request v{twelve,bit(4)|bit(5),bit(bid),2,998};
        pickup::Search sr(v);auto x=sr.advance(1);verify(v,x,1,1);
        std::vector<int> rest;for(int card=0;card<32;++card)if(!(twelve&bit(card)))rest.push_back(card);
        std::mt19937_64 rng(v.analysis_seed);Mask w=0;
        for(int j=0;j<10;++j){std::uniform_int_distribution<int> pick(j,19);std::swap(rest[j],rest[pick(rng)]);w|=bit(rest[j]);}
        Position pos;pos.hand={twelve&~v.required,w,~twelve&~w};pos.leader=v.leader;pos.declarer=0;
        pos.misere=bid==15;pos.trump=pos.misere?4:c::mode(bid);
        int tricks=optimized_uncached(pos);require(x.rows[0].histogram[tricks]==1,"fixed-pair DD differential");
    }
    // Cancellation after a partially evaluated world must resume without
    // double-counting, at the same seed and prefix.
    pickup::Search cancelled(r);int checks=0;bool stopped=false;
    try{cancelled.advance(2,[&](){return ++checks==5;});}catch(const std::runtime_error&){stopped=true;}
    require(stopped,"cancellation not observed");require(cancelled.advance(2)==q,"cancel/resume changed result");
    for(auto invalid:{pickup::Request{twelve,bit(31),bit(0),0,1},pickup::Request{twelve,0,bit(15)|bit(16),0,1},
                      pickup::Request{twelve,0,bit(26),0,1}}){
        bool rejected=false;try{pickup::Search bad(invalid);}catch(const std::invalid_argument&){rejected=true;}
        require(rejected,"invalid request accepted");
    }
    std::cout<<"pickup advice public input, candidate coverage, fixed choice, DD differential and cumulative cancellation PASS\n";
}
