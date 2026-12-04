#include "contract_order.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <array>
#include <algorithm>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
struct AResult{c::Auction auction;std::vector<int> calls;};
AResult bid(const TableDeal& d,int floor){
    AResult r{c::Auction(d.leader,floor),{}};
    while(!r.auction.finished){
        int b=c::bid_bot(r.auction,d.hands[r.auction.turn]);
        check(r.auction.allowed(b),"illegal bid");
        r.calls.push_back(b);r.auction.say(b);
        check(r.calls.size()<=60,"auction failed to terminate");
    }return r;
}
TableDeal hypothetical(const TableDeal& known,int owner,Mask w){
    // Evaluation only: keep the original own ten, public talon and lead.
    TableDeal d;d.leader=known.leader;d.talon=known.talon;
    d.hands[owner]=known.hands[owner];d.hands[(owner+1)%3]=w;
    d.hands[(owner+2)%3]=~(d.hands[owner]|d.talon|w);
    return d;
}
Mask draw(Mask unseen,std::mt19937_64& rng){
    std::array<int,20> a{};int j=0;
    for(Mask m=unseen;m;m&=m-1)a.at(j++)=std::countr_zero(m);
    check(j==20,"unseen count");
    Mask w=0;for(int k=0;k<10;++k){
        std::uniform_int_distribution<int> pick(k,19);
        std::swap(a[k],a[pick(rng)]);w|=bit(a[k]);
    }return w;
}
struct Pair{int x,y,a,b;};
Pair eval(const TableDeal& d,int owner,c::Convention co,c::ContractOrder a,c::ContractOrder b){
    int x=optimized(c::contract(d,owner,a.bid,a.discard));
    int y=optimized(c::contract(d,owner,b.bid,b.discard));
    check(x>=0&&x<=10&&y>=0&&y<=10,"solver trick count");
    return {x,y,c::single_whist_score3(a.bid,x,co),c::single_whist_score3(b.bid,y,co)};
}
struct Summary{
    unsigned n=0,down=0,up=0,old_made=0,new_made=0,new_set_old_made=0,old_set_new_made=0;
    std::int64_t old_sum=0,new_sum=0;int min=0,max=0;
    std::array<unsigned,11> old_hist{},new_hist{};
    void add(Pair p,int a,int b){
        int d=p.b-p.a;
        if(!n){min=d;max=d;}else{min=std::min(min,d);max=std::max(max,d);}
        ++n;down+=d<0;up+=d>0;old_sum+=p.a;new_sum+=p.b;
        ++old_hist[p.x];++new_hist[p.y];
        bool x=p.x>=c::level(a),y=p.y>=c::level(b);
        old_made+=x;new_made+=y;new_set_old_made+=x&&!y;old_set_new_made+=!x&&y;
    }
};
void summary(const char* label,const Summary& s){
    std::cout<<",\""<<label<<"\":{\"n\":"<<s.n<<",\"down\":"<<s.down<<",\"up\":"<<s.up<<",\"old_sum3\":"<<s.old_sum<<",\"new_sum3\":"<<s.new_sum
      <<",\"min3\":"<<s.min<<",\"max3\":"<<s.max<<",\"old_made\":"<<s.old_made<<",\"new_made\":"<<s.new_made
      <<",\"new_set_old_made\":"<<s.new_set_old_made<<",\"old_set_new_made\":"<<s.old_set_new_made<<",\"old_hist\":[";
    for(int i=0;i<11;++i){if(i)std::cout<<",";std::cout<<s.old_hist[i];}
    std::cout<<"],\"new_hist\":[";for(int i=0;i<11;++i){if(i)std::cout<<",";std::cout<<s.new_hist[i];}std::cout<<"]}";
}
int main(int argc,char** argv){
    check(argc==2,"convention argument");
    int co=std::stoi(argv[1]);check(co>=0&&co<=2,"convention");
    auto conv=static_cast<c::Convention>(co);
    constexpr unsigned OFFERED=80,STREAK_OFFERED=24,UNIFORM=128,CONDITIONAL=64,MAX_DRAWS=4096;
    const c::OrderConfig cfg{32,512,.05,4,128};
    std::cout<<std::setprecision(12);
    for(int streak=0;streak<=(co==2?2:0);++streak){
        unsigned offered=streak?STREAK_OFFERED:OFFERED,ordinary=0,misere=0,allpass=0;
        int floor=5*streak;
        // Streams are independently seeded. True deal seed never goes to selector.
        std::mt19937_64 deal_rng(202612040701ULL+streak),analysis_rng(202612040711ULL+streak),
            uniform_rng(202612040721ULL+streak),conditional_rng(202612040731ULL+streak);
        for(unsigned id=0;id<offered;++id){
            auto deal_seed=deal_rng(),analysis=analysis_rng(),us=uniform_rng(),cs=conditional_rng();
            auto d=table_deal(deal_seed,id%3);
            auto auction=bid(d,floor);auto& a=auction.auction;
            std::cout<<"OFFER {\"co\":"<<co<<",\"streak\":"<<streak<<",\"id\":"<<id<<",\"deal_seed\":\""<<deal_seed
              <<"\",\"owner\":"<<a.owner<<",\"floor\":"<<floor<<",\"high\":"<<a.high<<",\"calls\":[";
            for(unsigned k=0;k<auction.calls.size();++k){if(k)std::cout<<",";std::cout<<auction.calls[k];}std::cout<<"]}"<<std::endl;
            if(a.owner<0){++allpass;continue;}if(a.high==c::misere_bid){++misere;continue;}++ordinary;
            const int owner=a.owner;
            const c::ContractOrderView v{d.hands[owner]|d.talon,a,conv};
            auto start=std::chrono::steady_clock::now();
            auto r=c::search_order(v,cfg,analysis);
            double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            for(auto o:{r.baseline,r.chosen,r.challenger,r.fallback})
                check(a.contract_allowed(o.bid)&&std::popcount(o.discard)==2&&!(o.discard&~v.twelve),"illegal order");
            check(r.baseline.bid==a.high&&r.baseline.discard==c::discard_bot(v.twelve,a.high,analysis),"baseline mismatch");
            Summary actual,uniform,conditioned,proposal;
            actual.add(eval(d,owner,conv,r.baseline,r.chosen),r.baseline.bid,r.chosen.bid);
            std::mt19937_64 ur(us),cr(cs);
            for(unsigned j=0;j<UNIFORM;++j){
                auto h=hypothetical(d,owner,draw(~v.twelve,ur));
                auto p=eval(h,owner,conv,r.baseline,r.chosen);uniform.add(p,r.baseline.bid,r.chosen.bid);
                if(r.chosen==r.challenger)proposal.add(p,r.baseline.bid,r.challenger.bid);
                else proposal.add(eval(h,owner,conv,r.baseline,r.challenger),r.baseline.bid,r.challenger.bid);
            }
            // Exact public auction replay, conditional on the fixed policy.
            // Rejection sampling and a fixed attempt cap; no selection feedback.
            unsigned tries=0;
            while(tries<MAX_DRAWS&&conditioned.n<CONDITIONAL){
                ++tries;auto h=hypothetical(d,owner,draw(~v.twelve,cr));
                auto b=bid(h,floor);
                if(b.calls!=auction.calls)continue;
                check(b.auction.high==a.high&&b.auction.owner==owner,"matched calls changed winner");
                conditioned.add(eval(h,owner,conv,r.baseline,r.chosen),r.baseline.bid,r.chosen.bid);
            }
            std::cout<<"CASE {\"co\":"<<co<<",\"streak\":"<<streak<<",\"id\":"<<id
              <<",\"leader\":"<<d.leader<<",\"owner\":"<<owner<<",\"own10\":"<<d.hands[owner]<<",\"talon\":"<<d.talon
              <<",\"twelve\":"<<v.twelve<<",\"old\":"<<r.baseline.bid<<",\"chosen\":"<<r.chosen.bid<<",\"challenger\":"<<r.challenger.bid
              <<",\"old_discard\":"<<r.baseline.discard<<",\"new_discard\":"<<r.chosen.discard<<",\"challenger_discard\":"<<r.challenger.discard
              <<",\"proof\":"<<r.proven_optimum<<",\"confirmed\":"<<r.confirmed<<",\"guaranteed\":"<<r.chosen_lower
              <<",\"equivalent_only\":"<<(r.chosen.bid==r.baseline.bid&&c::canonical_discard(v.twelve,r.chosen.discard)==c::canonical_discard(v.twelve,r.baseline.discard))
              <<",\"dd\":"<<r.dd_requests<<",\"ms\":"<<ms<<",\"legal\":"<<r.legal_orders<<",\"canonical\":"<<r.equivalence_orders
              <<",\"confirm_lcb3\":"<<r.confirmation_lcb3<<",\"audit_down\":"<<r.confirmation.weighted_audit_downside<<",\"conditional_draws\":"<<tries;
            summary("actual",actual);summary("uniform",uniform);summary("conditioned",conditioned);summary("proposal",proposal);
            std::cout<<"}"<<std::endl;
        }
        check(ordinary+misere+allpass==offered,"cohort coverage");
        std::cout<<"COHORT {\"co\":"<<co<<",\"streak\":"<<streak<<",\"offered\":"<<offered<<",\"ordinary\":"<<ordinary<<",\"misere\":"<<misere<<",\"allpass\":"<<allpass<<"}"<<std::endl;
    }
    std::cout<<"P0.4b BENCHMARK COMPLETED"<<std::endl;
}
