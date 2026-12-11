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
int main(){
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
