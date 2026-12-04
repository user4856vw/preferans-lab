#include "contract_order.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <type_traits>
using namespace pref;
using namespace pref::competitive;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
Mask cards(std::initializer_list<const char*> ns){
    Mask m=0;for(auto n:ns){auto s=std::string("SHDC").find(n[0]),r=std::string("AKQJT987").find(n[1]);check(s<4&&r<8,"card");m|=bit(8*s+r);}return m;
}
Auction auction(int lead,int owner){Auction a(lead);while(a.turn!=owner)a.say(pass);a.say(0);while(!a.finished)a.say(pass);return a;}
const OrderConfig cfg{32,512,.05,4,128,512,2048};
unsigned failures=0;
void run(const ContractOrderView& v,const char* cohort,int id,std::uint64_t as,std::uint64_t hs){
    auto start=std::chrono::steady_clock::now();
    auto h=search_order_hybrid_adaptive(v,cfg,4,as);
    auto hms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    start=std::chrono::steady_clock::now();auto fixed=search_order_hybrid(v,cfg,4,as);
    auto fixedms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    start=std::chrono::steady_clock::now();auto r3=search_order_revision3(v,cfg,as);
    auto r3ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    start=std::chrono::steady_clock::now();auto r5=search_order(v,cfg,as);
    auto r5ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    check(v.auction.contract_allowed(h.chosen.bid)&&std::popcount(h.chosen.discard)==2&&!(h.chosen.discard&~v.twelve),"illegal hybrid decision");
    if(!h.proven_optimum&&!h.confirmed)check(h.chosen==h.fallback,"unconfirmed order");
    if(h.confirmed){bool found=false;for(auto t:h.trials)if(t.order==h.chosen)found=t.accepted&&t.audited&&t.base_lcb3>0&&(!h.reference_confirmed||h.chosen==h.reference||t.reference_lcb3>0);check(found,"invalid accepted order");}
    for(std::size_t i=1;i<h.stages.size();++i)check(h.stages[i].keys<=h.stages[i-1].keys&&h.stages[i].worlds>h.stages[i-1].worlds,"bad stage");
    check(h.final_requests<=h.final_budget,"final budget");
    for(std::size_t i=1;i<h.looks.size();++i)check(h.looks[i].worlds>h.looks[i-1].worlds&&h.looks[i].keys<=h.looks[i-1].keys&&h.looks[i].requests>=h.looks[i-1].requests,"invalid confirmation looks");
    if(!h.looks.empty())check(h.looks.front().alpha*2*h.final_orders*h.looks.size()<=cfg.alpha+1e-12,"alpha allocation");
    auto pf=paired_scores(v,h.chosen,fixed.chosen,2048,hs);
    auto p3=paired_scores(v,h.chosen,r3.chosen,2048,hs),p5=paired_scores(v,h.chosen,r5.chosen,2048,hs);
    std::cout<<"H4_CASE cohort="<<cohort<<" id="<<id<<" co="<<int(v.convention)<<" twelve="<<v.twelve<<" owner="<<v.auction.owner<<" lead="<<v.auction.first<<" floor="<<v.auction.high
      <<" hybrid="<<h.chosen.bid<<" hd="<<h.chosen.discard<<" rev3="<<r3.chosen.bid<<" d3="<<r3.chosen.discard<<" rev5b="<<r5.chosen.bid<<" d5="<<r5.chosen.discard
      <<" fallback="<<h.fallback.bid<<" reference="<<h.reference.bid<<" ref_discard="<<h.reference.discard<<" ref_confirmed="<<h.reference_confirmed<<" confirmed="<<h.confirmed<<" proven="<<h.proven_optimum
      <<" keys="<<h.keys<<" final_keys="<<h.final_keys<<" final_orders="<<h.final_orders<<" discovery_dd="<<h.discovery_requests<<" comparison_dd="<<h.comparison_requests<<" final_dd="<<h.final_requests<<" audit_dd="<<h.audit_requests
      <<" fixed_bid="<<fixed.chosen.bid<<" fixed_discard="<<fixed.chosen.discard<<" fixed_dd="<<fixed.requests()<<" fixed_final_dd="<<fixed.final_requests<<" fixed_ms="<<fixedms<<" final_budget="<<h.final_budget<<" looks="<<h.looks.size()<<" unresolved="<<h.unresolved<<" budget_limited="<<h.budget_limited
      <<" mean_vs_fixed="<<pf.mean<<" variance_vs_fixed="<<pf.variance<<" down_vs_fixed="<<pf.negative<<" min_vs_fixed="<<pf.minimum
      <<" hdd="<<h.requests()<<" dd3="<<r3.dd_requests<<" dd5="<<r5.dd_requests<<" hms="<<hms<<" ms3="<<r3ms<<" ms5="<<r5ms
      <<" mean_vs3="<<p3.mean<<" variance_vs3="<<p3.variance<<" down_vs3="<<p3.negative<<" min_vs3="<<p3.minimum
      <<" mean_vs5="<<p5.mean<<" variance_vs5="<<p5.variance<<" down_vs5="<<p5.negative<<" min_vs5="<<p5.minimum<<" holdout="<<p3.n<<std::endl;
    for(auto l:h.looks)std::cout<<"H4_LOOK cohort="<<cohort<<" id="<<id<<" worlds="<<l.worlds<<" keys="<<l.keys<<" eligible="<<l.eligible<<" deferred="<<l.deferred<<" dd="<<l.requests<<" alpha="<<l.alpha<<std::endl;
    for(auto s:h.stages)std::cout<<"H3_STAGE cohort="<<cohort<<" id="<<id<<" worlds="<<s.worlds<<" keys="<<s.keys<<" deferred="<<s.deferred<<" dd="<<s.requests<<std::endl;
    for(auto t:h.trials)std::cout<<"H3_TRIAL cohort="<<cohort<<" id="<<id<<" bid="<<t.order.bid<<" discard="<<t.order.discard<<" mean3="<<t.mean3<<" base_lcb3="<<t.base_lcb3<<" ref_lcb3="<<t.reference_lcb3<<" eligible_or_audit_pass="<<t.accepted<<" audited="<<t.audited<<std::endl;
    std::string kind=cohort;
    if((kind=="AK004"&&(h.chosen==h.fallback||p3.mean< -1e-9))||(kind=="FIX55"&&(h.chosen==r3.chosen||p3.mean<=0))){
        ++failures;std::cout<<"H4_REGRESSION cohort="<<cohort<<" id="<<id<<std::endl;
    }
}
int main(int argc,char** argv){
    static_assert(!std::is_constructible_v<ContractOrderView,TableDeal>);
    std::cout<<std::setprecision(12);
    check(argc==2,"cohort argument");
    std::string group=argv[1];
    if(group=="fixtures"){
        Mask strong=cards({"CA","CK","CQ","CJ","CT","C9","C8","C7","SA","SK","SQ","SJ"});
        for(int l=0;l<3;++l)for(int co=0;co<3;++co){
            ContractOrderView v{strong,auction(l,l),static_cast<Convention>(co)};
            for(unsigned seed=0;seed<32;++seed){
                auto h=search_order_hybrid_adaptive(v,cfg,4,seed);
                check(h.proven_optimum&&level(h.chosen.bid)==10&&cash_certificate(v,h.chosen).lower()==10&&h.requests()==0,"lost exact ten");
            }
        }
        Mask kaplun=cards({"SA","SK","SJ","S8","S7","CA","CK","C8","C7","DA","H8","H7"});
        for(int l=0;l<3;++l)for(int co=0;co<3;++co)run({kaplun,auction(l,0),static_cast<Convention>(co)},"AK004",l*3+co,202612040503ULL+l,202612041101ULL+l);
        std::mt19937_64 dr(202612040701ULL),ar(202612040711ULL);
        std::uint64_t ds=0,as=0;for(int i=0;i<=55;++i){ds=dr();as=ar();}
        auto d=table_deal(ds,55%3);Auction a(d.leader);while(!a.finished)a.say(bid_bot(a,d.hands[a.turn]));
        for(int co=0;co<3;++co)run({d.hands[a.owner]|d.talon,a,static_cast<Convention>(co)},"FIX55",co,as,202612041001ULL);
    }else if(group=="new"){
        // Unseen offers, first 12 ordinary, convention assigned before
        // any search results. Distinct from H1/H2 and historical cohorts.
        std::mt19937_64 dr(202612042101ULL),ar(202612042102ULL),hr(202612042103ULL);
        unsigned ordinary=0,allpass=0,misere=0;
        for(unsigned id=0;id<64&&ordinary<12;++id){
            auto d=table_deal(dr(),id%3);auto as=ar(),hs=hr();Auction a(d.leader);
            while(!a.finished)a.say(bid_bot(a,d.hands[a.turn]));
            if(a.owner<0){++allpass;continue;}if(a.high==misere_bid){++misere;continue;}
            run({d.hands[a.owner]|d.talon,a,static_cast<Convention>(ordinary%3)},"NEW",id,as,hs);++ordinary;
        }
        check(ordinary==12,"insufficient ordinary");std::cout<<"H4_COHORT ordinary="<<ordinary<<" allpass="<<allpass<<" misere="<<misere<<std::endl;
    }else throw std::invalid_argument("unknown cohort");
    std::cout<<"H4_REGRESSION_COUNT "<<failures<<std::endl;return failures?1:0;
}
