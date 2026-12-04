#include "contract_closed_harness.hpp"
#include <ctime>
#include <string>

constexpr unsigned offers=36;
const c::OrderConfig cfg{32,512,.05,4,128,512,2048};
struct Measurement {
    double ms=0,cpu_ms=0;
    SolverMetrics metrics{};
};
template<class F> auto measure(F f,Measurement& m){
    // Isolate root-cache reuse across selectors and deals. Do not claim
    // process-cold performance: native solver and suit-table caches persist.
    reset_solver_metrics(true);
    auto wall=std::chrono::steady_clock::now();auto cpu=std::clock();
    auto r=f();
    m.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-wall).count();
    m.cpu_ms=1000.0*(std::clock()-cpu)/CLOCKS_PER_SEC;
    m.metrics=solver_metrics();return r;
}
void print_measure(const char* label,Measurement m,std::uint64_t dd){
    std::cout<<",\""<<label<<"\":{\"ms\":"<<m.ms<<",\"cpu_ms\":"<<m.cpu_ms<<",\"dd_requests\":"<<dd
      <<",\"solves\":"<<m.metrics.solves<<",\"hits\":"<<m.metrics.hits<<"}";
}
void verify_hybrid(const c::ContractOrderView& v,const c::HybridResult& h){
    check(v.auction.contract_allowed(h.chosen.bid)&&std::popcount(h.chosen.discard)==2&&!(h.chosen.discard&~v.twelve),"illegal hybrid decision");
    if(h.proven_optimum)check(c::cash_certificate(v,h.chosen).lower()==10||h.chosen==h.fallback,"exact result invariant");
    if(!h.proven_optimum&&!h.confirmed)check(h.chosen==h.fallback,"unconfirmed order");
    if(h.confirmed){
        bool found=false;for(auto t:h.trials)if(t.order==h.chosen)
            found=t.accepted&&t.audited&&t.base_lcb3>0&&(!h.reference_confirmed||h.chosen==h.reference||t.reference_lcb3>0);
        check(found,"invalid accepted order");
    }
    check(h.final_requests<=h.final_budget,"confirmation budget");
    for(std::size_t i=1;i<h.looks.size();++i)
        check(h.looks[i].worlds>h.looks[i-1].worlds&&h.looks[i].keys<=h.looks[i-1].keys&&h.looks[i].requests>=h.looks[i-1].requests,"invalid confirmation looks");
    if(!h.looks.empty())check(h.looks.front().alpha*2*h.final_orders*h.looks.size()<=cfg.alpha+1e-12,"alpha allocation");
}
int main(int argc,char** argv){
    static_assert(!std::is_constructible_v<c::ContractOrderView,TableDeal>);
    check(argc==3,"convention/shard arguments");
    int co=std::stoi(argv[1]),shard=std::stoi(argv[2]);check(co>=0&&co<=2&&shard>=0&&shard<=1,"invalid shard");
    auto conv=static_cast<c::Convention>(co);
    std::cout<<std::setprecision(12);
    Counters counts;unsigned offered=0,ordinary=0,allpass=0,misere=0,executed=0,contract_swaps=0;
    // Never used in H1-H4. All offers fixed in advance, not filtered on
    // DD, play outcome, or favorable comparison. Same deals/auction/seed
    // across conventions. Independent latency-order and play streams.
    std::mt19937_64 dr(202612050501ULL),ar(202612050502ULL),pr(202612050503ULL),
        hr(202612050504ULL),lr(202612050505ULL+co);
    for(unsigned id=0;id<offers;++id){
        auto ds=dr(),as=ar(),ps=pr(),hs=hr(),ls=lr();
        if(id%2!=unsigned(shard))continue;
        ++offered;auto d=table_deal(ds,id%3);c::Auction a(d.leader);
        std::vector<int> calls;
        while(!a.finished){int b=c::bid_bot(a,d.hands[a.turn]);check(a.allowed(b),"invalid bid");a.say(b);calls.push_back(b);check(calls.size()<=60,"auction termination");}
        std::cout<<"OFFER {\"co\":"<<co<<",\"id\":"<<id<<",\"owner\":"<<a.owner<<",\"high\":"<<a.high<<",\"seed\":\""<<ds<<"\"}"<<std::endl;
        if(a.owner<0){++allpass;continue;}if(a.high==c::misere_bid){++misere;continue;}
        ++ordinary;
        auto project=[&](const TableDeal& deal){return c::ContractOrderView{deal.hands[a.owner]|deal.talon,a,conv};};
        const auto v=project(d);
        c::HybridResult h;c::OrderSearch r3;Measurement hm,rm;
        bool hybrid_first=bool(ls&1);
        auto hybrid_run=[&]{h=measure([&]{return c::search_order_hybrid_adaptive(v,cfg,4,as);},hm);};
        auto rev3_run=[&]{r3=measure([&]{return c::search_order_revision3(v,cfg,as);},rm);};
        if(hybrid_first){hybrid_run();rev3_run();}else{rev3_run();hybrid_run();}
        verify_hybrid(v,h);
        check(a.contract_allowed(r3.chosen.bid),"illegal rev3 contract");
        check(hm.metrics.solves+hm.metrics.hits==h.requests(),"hybrid solver accounting");
        check(rm.metrics.solves+rm.metrics.hits==r3.dd_requests,"rev3 solver accounting");
        // Contract-view substitution for first ordinary deal per shard.
        // Keep auction fixed as public history, swap only concealed hands.
        // Neither actual hidden allocation nor deal seed enters the selector.
        if(ordinary==1){
            auto alt=d;std::swap(alt.hands[(a.owner+1)%3],alt.hands[(a.owner+2)%3]);
            check(alt.hands!=d.hands&&project(alt).twelve==v.twelve,"invalid concealed substitution");
            reset_solver_metrics(true);
            auto again=c::search_order_hybrid_adaptive(project(alt),cfg,4,as);
            check(again.chosen==h.chosen&&again.requests()==h.requests()&&again.confirmed==h.confirmed,"hidden substitution changed contract");
            ++contract_swaps;
        }
        // Independent paired DD holdout. Not part of either selection or
        // latency measurement; samples within a deal not independent deals.
        auto p=c::paired_scores(v,h.chosen,r3.chosen,512,hs);
        bool identical=h.chosen==r3.chosen;
        std::cout<<"LATENCY {\"co\":"<<co<<",\"id\":"<<id<<",\"owner\":"<<a.owner<<",\"leader\":"<<a.first<<",\"floor\":"<<a.high
          <<",\"hybrid_first\":"<<hybrid_first<<",\"first_in_process\":"<<(ordinary==1)
          <<",\"old_bid\":"<<r3.chosen.bid<<",\"new_bid\":"<<h.chosen.bid<<",\"old_discard\":"<<r3.chosen.discard<<",\"new_discard\":"<<h.chosen.discard
          <<",\"identical\":"<<identical<<",\"confirmed\":"<<h.confirmed<<",\"proven\":"<<h.proven_optimum
          <<",\"looks\":"<<h.looks.size()<<",\"unresolved\":"<<h.unresolved<<",\"budget_limited\":"<<h.budget_limited
          <<",\"holdout_n\":"<<p.n<<",\"holdout_mean3\":"<<p.mean<<",\"holdout_down\":"<<p.negative<<",\"holdout_min3\":"<<p.minimum;
        print_measure("old",rm,r3.dd_requests);print_measure("new",hm,h.requests());std::cout<<"}"<<std::endl;
        // Exact same closed-information tactical policy for each selector.
        // Only identical (not merely DD-equivalent) orders reuse a play.
        for(int policy=0;policy<2;++policy){
            auto pol=policy?DecisionPolicy::Mean:DecisionPolicy::Vote;unsigned samples=policy?32:16;
            auto old=game(d,a,r3.chosen,conv,samples,pol,ps,counts,true);++executed;
            auto newer=identical?old:game(d,a,h.chosen,conv,samples,pol,ps,counts,true);
            if(!identical)++executed;
            std::cout<<"CASE {\"co\":"<<co<<",\"id\":"<<id<<",\"policy\":"<<policy<<",\"samples\":"<<samples
              <<",\"owner\":"<<a.owner<<",\"leader\":"<<d.leader<<",\"floor\":"<<a.high<<",\"twelve\":"<<v.twelve
              <<",\"old_bid\":"<<r3.chosen.bid<<",\"new_bid\":"<<h.chosen.bid<<",\"old_discard\":"<<r3.chosen.discard<<",\"new_discard\":"<<h.chosen.discard
              <<",\"identical\":"<<identical;
            result("old",old,a.owner);result("new",newer,a.owner);std::cout<<"}"<<std::endl;
        }
    }
    check(offered==ordinary+allpass+misere,"coverage");
    check(counts.views==std::uint64_t(executed)*30&&counts.swap==std::uint64_t(executed)*5,"audit accounting");
    std::cout<<"COHORT {\"co\":"<<co<<",\"shard\":"<<shard<<",\"offered\":"<<offered<<",\"ordinary\":"<<ordinary<<",\"allpass\":"<<allpass<<",\"misere\":"<<misere<<"}"<<std::endl;
    std::cout<<"AUDIT {\"co\":"<<co<<",\"shard\":"<<shard<<",\"executed\":"<<executed<<",\"views\":"<<counts.views<<",\"swaps\":"<<counts.swap<<",\"distinct\":"<<counts.distinct<<",\"decisions\":"<<counts.decisions<<",\"contract_swaps\":"<<contract_swaps<<"}"<<std::endl;
    std::cout<<"H5A_COMPLETE"<<std::endl;
}
