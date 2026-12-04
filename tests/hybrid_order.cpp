#include "hybrid_suit.hpp"
#include <iostream>
#include <iomanip>
#include <numeric>
#include <chrono>
#include <set>
#include <limits>
#include <type_traits>
using namespace pref;
using namespace pref::competitive;
using namespace pref::competitive::hybrid;
void check(bool x,const char* why){if(!x)throw std::runtime_error(why);}
Mask cards(std::initializer_list<const char*> ns){
    Mask m=0;for(auto n:ns){auto s=std::string("SHDC").find(n[0]),r=std::string("AKQJT987").find(n[1]);check(s<4&&r<8,"card");m|=bit(8*s+r);}return m;
}
Auction auction(int lead,int owner){
    Auction a(lead);while(a.turn!=owner)a.say(pass);a.say(0);while(!a.finished)a.say(pass);return a;
}
void verify_tables(SuitTables& tab){
    unsigned keys=0;std::uint64_t allocations=0;
    // Exhaustive coverage of all disjoint own/dead masks, every relative lead.
    for(unsigned own=0;own<256;++own)for(unsigned dead=0;dead<256;++dead){
        if((own&dead)||std::popcount(dead)>2)continue;
        int k=8-std::popcount(own|dead);
        for(int l=0;l<3;++l){
            auto& h=tab.get(own,dead,l);++keys;
            for(int j=0;j<=8;++j){
                unsigned n=0;
                for(int t=0;t<=8;++t)for(int c=0;c<2;++c){
                    n+=h[j][t][c];
                    if(h[j][t][c]){
                        check(t<=std::popcount(own),"too many isolated tricks");
                        if(c)check(t>0&&std::popcount(own)>=std::max(j,k-j),"invalid control");
                    }
                    // Defense seat rotation/reflection with swapped labels:
                    // own lead order is not invariant under reflection in
                    // general; compare only when one defender is empty below.
                }
                check(n==choose(k,j),"conditional multiplicity");
                allocations+=n;
            }
        }
    }
    // Known exact isolated positions.
    check(suit_value({1,2,4},0)==3,"ace cash");
    check(suit_value({2,1,4},0)==0,"king loses to ace");
    check(suit_value({3,4,8},1)==5,"AK control");
    check(suit_value({1,6,8},0)==2,"ace wins but suit not exhausted");
    check(suit_value({0,1,2},1)==0,"void declarer");
    std::cout<<"H1_TABLES keys="<<keys<<" labeled_allocations="<<allocations<<" cache="<<tab.size()<<std::endl;
}
using Key=std::pair<Mask,int>;
struct Candidate{
    Key key;
    Hist hist{};
    std::int64_t proxy=std::numeric_limits<std::int64_t>::min();
    int heuristic=0;
    std::vector<std::size_t> orders;
};
void census(SuitTables& tab,const ContractOrderView& v,const char* cohort,int id,std::uint64_t aseed,std::uint64_t bseed){
    auto start=std::chrono::steady_clock::now();
    std::map<Key,Candidate> candidates;std::vector<ContractOrder> orders;
    for(Mask a=v.twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        Mask d=canonical_discard(v.twelve,bit(std::countr_zero(a))|bit(std::countr_zero(b)));
        for(int m=0;m<5;++m){
            Key key{d,m};if(candidates.contains(key))continue;
            Candidate c;c.key=key;c.heuristic=strength(v.twelve&~d,m);
            for(int l=6;l<=10;++l){
                int bid=rank(l,m);if(!v.auction.contract_allowed(bid))continue;
                ContractOrder o{bid,d};
                if(c.orders.empty()){
                    c.hist=histogram(tab,v,o);
                    check(std::accumulate(c.hist.begin(),c.hist.end(),std::uint64_t(0))==184756,"joint capacity mass");
                }
                c.proxy=std::max(c.proxy,surrogate_score(c.hist,bid,v.convention));
                c.orders.push_back(orders.size());orders.push_back(o);
            }
            if(!c.orders.empty())candidates.emplace(key,std::move(c));
        }
    }
    check(!orders.empty(),"no legal orders");
    std::vector<const Candidate*> analytic,heuristic;
    for(auto& [key,c]:candidates){analytic.push_back(&c);heuristic.push_back(&c);}
    std::sort(analytic.begin(),analytic.end(),[](auto a,auto b){
        if(a->proxy!=b->proxy)return a->proxy>b->proxy;return a->key<b->key;});
    std::sort(heuristic.begin(),heuristic.end(),[](auto a,auto b){
        if(a->heuristic!=b->heuristic)return a->heuristic>b->heuristic;return a->key<b->key;});
    auto proxy_us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
    // Two independent uniform common-world censuses. Finite reference,
    // not ground truth or statistically established optimality.
    constexpr unsigned na=32,nb=32;
    auto ea=evaluate_orders(v,orders,na,aseed),eb=evaluate_orders(v,orders,nb,bseed);
    auto best=[&](const std::vector<const Candidate*>& r,std::size_t n,const auto& e){
        std::size_t w=r[0]->orders[0];
        for(std::size_t i=0;i<std::min(n,r.size());++i)for(auto x:r[i]->orders)
            if(e[x].score3>e[w].score3||(e[x].score3==e[w].score3&&x<w))w=x;
        return w;
    };
    auto full=best(analytic,analytic.size(),ea),fullb=best(analytic,analytic.size(),eb);
    auto score_rank=[&](const std::vector<const Candidate*>& r,const auto& e,std::size_t winner){
        for(std::size_t i=0;i<r.size();++i)for(auto x:r[i]->orders)
            if(e[x].score3==e[winner].score3)return i+1;
        throw std::logic_error("winner absent");
    };
    std::cout<<"H2_CASE cohort="<<cohort<<" id="<<id<<" twelve="<<v.twelve<<" owner="<<v.auction.owner<<" lead="<<v.auction.first<<" floor="<<v.auction.high<<" co="<<int(v.convention)
      <<" keys="<<analytic.size()<<" orders="<<orders.size()<<" proxy_us="<<proxy_us<<" reference_worlds="<<na<<" holdout_worlds="<<nb
      <<" full_a_bid="<<orders[full].bid<<" full_a_discard="<<orders[full].discard<<" full_b_bid="<<orders[fullb].bid<<" full_b_discard="<<orders[fullb].discard
      <<" reference_a_on_b3="<<double(eb[full].score3)/nb<<" reference_b_best3="<<double(eb[fullb].score3)/nb<<std::endl;
    for(int method=0;method<2;++method){
        auto& r=method?heuristic:analytic;
        for(unsigned k:{1u,2u,4u,8u,16u,32u}){
            auto w=best(r,k,ea);
            std::cout<<"H2_RANK cohort="<<cohort<<" id="<<id<<" method="<<(method?"strength":"isolated_joint")<<" k="<<k
              <<" actual_keys="<<std::min<std::size_t>(k,r.size())
              <<" rank_a="<<score_rank(r,ea,full)<<" rank_b="<<score_rank(r,eb,fullb)
              <<" regret_a3="<<double(ea[full].score3-ea[w].score3)/na
              <<" delta_b3="<<double(eb[w].score3-eb[full].score3)/nb
              <<" regret_b_oracle3="<<double(eb[fullb].score3-eb[w].score3)/nb
              <<" bid="<<orders[w].bid<<" discard="<<orders[w].discard<<std::endl;
        }
    }
    std::cout<<"H2_DONE cohort="<<cohort<<" id="<<id<<" elapsed_ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()<<std::endl;
}
int main(){
    std::cout<<std::setprecision(10);
    static_assert(!std::is_constructible_v<ContractOrderView,TableDeal>);
    SuitTables tables;auto begin=std::chrono::steady_clock::now();verify_tables(tables);
    std::cout<<"H1_MS "<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-begin).count()<<std::endl;
    // Explicit count identity independent of proxy scoring.
    check(choose(20,10)==184756,"world count");
    Mask kaplun=cards({"SA","SK","SJ","S8","S7","CA","CK","C8","C7","DA","H8","H7"});
    for(int l=0;l<3;++l)for(int co=0;co<3;++co)
        census(tables,{kaplun,auction(l,0),static_cast<Convention>(co)},"AK-B-004",3*l+co,202612041301ULL+l,202612041401ULL+l);
    std::mt19937_64 dr(202612040701ULL);
    std::uint64_t ds=0;for(int i=0;i<=55;++i)ds=dr();
    auto d55=table_deal(ds,55%3);Auction a55(d55.leader);
    while(!a55.finished)a55.say(bid_bot(a55,d55.hands[a55.turn]));
    check(a55.owner>=0&&a55.high!=misere_bid,"#55 ordinary");
    for(int co=0;co<3;++co)census(tables,{d55.hands[a55.owner]|d55.talon,a55,static_cast<Convention>(co)},"FIX55",co,202612041302ULL,202612041402ULL);
    // New deal seed, no selection based on DD or proxy outcomes.
    // First 12 ordinary auction winners, record excluded all-pass/misere.
    std::mt19937_64 deals(202612041501ULL);
    unsigned ordinary=0,allpass=0,misere=0;
    for(int id=0;id<64&&ordinary<12;++id){
        auto d=table_deal(deals(),id%3);Auction a(d.leader);
        while(!a.finished)a.say(bid_bot(a,d.hands[a.turn]));
        if(a.owner<0){++allpass;continue;}
        if(a.high==misere_bid){++misere;continue;}
        census(tables,{d.hands[a.owner]|d.talon,a,static_cast<Convention>(ordinary%3)},"NEW",id,202612041601ULL+id,202612041701ULL+id);
        ++ordinary;
    }
    std::cout<<"H2_COHORT ordinary="<<ordinary<<" allpass="<<allpass<<" misere="<<misere<<std::endl;
    check(ordinary==12,"insufficient ordinary deals");
    std::cout<<"HYBRID_H1_H2_COMPLETE"<<std::endl;
}
