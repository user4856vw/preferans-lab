#include "contract_order.hpp"
#include <set>
#include <map>
#include <stdexcept>
namespace pref::competitive {
namespace {
void validate_view(const ContractOrderView& v,unsigned n){
    const auto& a=v.auction;
    if(std::popcount(v.twelve)!=12||!a.finished||a.owner<0||a.owner>=seats||
       a.first<0||a.first>=seats||a.high<0||a.high>last_bid||
       !a.contract_allowed(a.high)||a.high==misere_bid||
       static_cast<unsigned>(v.convention)>2||!n||n>184756)
        throw std::invalid_argument("invalid ordinary contract order view/budget");
}
void validate_order(const ContractOrderView& v,const ContractOrder& o){
    if(!v.auction.contract_allowed(o.bid)||o.bid==misere_bid||
       std::popcount(o.discard)!=2||(o.discard&~v.twelve))
        throw std::invalid_argument("invalid final contract/discard");
}
// Draw distinct allocations uniformly without replacement. A random
// permutation of the 20 cards induces a uniform 10-card subset.
std::vector<Mask> worlds_for(Mask twelve,unsigned n,std::uint64_t seed){
    std::vector<int> cards;for(Mask m=~twelve;m;m&=m-1)cards.push_back(std::countr_zero(m));
    std::mt19937_64 rng(seed);
    std::vector<Mask> out;out.reserve(n);
    // Enumerate the finite support directly for a census, avoiding the
    // coupon collector cost near exhaustion.
    if(n==184756){
        for(unsigned bits=0;bits<(1u<<20);++bits)if(std::popcount(bits)==10){
            Mask w=0;for(int i=0;i<20;++i)if(bits&(1u<<i))w|=bit(cards[i]);out.push_back(w);
        }
        return out;
    }
    // Partial Fisher-Yates on the support for reproducible sampling without
    // replacement, independent of candidate enumeration or score.
    std::vector<Mask> support;support.reserve(184756);
    for(unsigned bits=0;bits<(1u<<20);++bits)if(std::popcount(bits)==10){
        Mask w=0;for(int i=0;i<20;++i)if(bits&(1u<<i))w|=bit(cards[i]);support.push_back(w);
    }
    for(unsigned i=0;i<n;++i){
        std::uniform_int_distribution<unsigned> pick(i,static_cast<unsigned>(support.size()-1));
        std::swap(support[i],support[pick(rng)]);out.push_back(support[i]);
    }
    return out;
}
using Key=std::pair<Mask,int>;
using Hist=std::array<unsigned,11>;
Hist histogram(const ContractOrderView& v,Mask dead,int trump,const std::vector<Mask>& worlds){
    Hist h{};Position p;p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=trump;
    p.hand[p.declarer]=v.twelve&~dead;
    for(Mask w:worlds){
        p.hand[(p.declarer+1)%3]=w;p.hand[(p.declarer+2)%3]=~v.twelve&~w;
        validate(p);int t=optimized(p);if(t<0||t>10)throw std::logic_error("invalid DD trick count");++h[t];
    }
    return h;
}
OrderEvaluation evaluate(const ContractOrderView& v,ContractOrder o,const Hist& h){
    OrderEvaluation e{o,h,0};
    for(int t=0;t<=10;++t)e.score3+=std::int64_t(h[t])*single_whist_score3(o.bid,t,v.convention);
    return e;
}
bool better(const OrderEvaluation& a,const OrderEvaluation& b){
    if(a.score3!=b.score3)return a.score3>b.score3;
    // On equal estimated value retain the lower contract; deterministic mask
    // ordering breaks only the remaining exact ties.
    if(a.order.bid!=b.order.bid)return a.order.bid<b.order.bid;
    return a.order.discard<b.order.discard;
}
}
int single_whist_score3(int b,int t,Convention c){
    if(b<0||b>last_bid||b==misere_bid||t<0||t>10||static_cast<unsigned>(c)>2)
        throw std::invalid_argument("invalid conditional settlement");
    auto l=settlement(0,b,2,{t,10-t,0},true,c);
    int pool=2*l.pool[0]-l.pool[1]-l.pool[2];
    int mountain=l.mountain[1]+l.mountain[2]-2*l.mountain[0];
    int net=l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0];
    return 10*((leningrad(c)?2:1)*pool+mountain)+3*net;
}
std::vector<OrderEvaluation> evaluate_orders(const ContractOrderView& v,const std::vector<ContractOrder>& orders,unsigned n,std::uint64_t seed){
    validate_view(v,n);
    for(auto o:orders)validate_order(v,o);
    auto worlds=worlds_for(v.twelve,n,seed);
    std::map<Key,Hist> cache;std::vector<OrderEvaluation> out;
    for(auto o:orders){Key k{o.discard,mode(o.bid)};
        auto it=cache.find(k);if(it==cache.end())it=cache.emplace(k,histogram(v,k.first,k.second,worlds)).first;
        out.push_back(evaluate(v,o,it->second));
    }
    return out;
}
OrderSearch search_order(const ContractOrderView& v,unsigned n,std::uint64_t seed){
    validate_view(v,n);std::vector<ContractOrder> orders;
    for(Mask a=v.twelve;a;a&=a-1)for(Mask c=a&(a-1);c;c&=c-1){
        Mask dead=bit(std::countr_zero(a))|bit(std::countr_zero(c));
        for(int b=0;b<=last_bid;++b)if(v.auction.contract_allowed(b))orders.push_back({b,dead});
    }
    OrderSearch out;out.worlds=n;out.candidates=evaluate_orders(v,orders,n,seed);
    if(out.candidates.empty())throw std::logic_error("no legal contract");
    out.best=out.candidates.front();
    ContractOrder old{v.auction.high,discard_bot(v.twelve,v.auction.high,seed)};
    std::set<Key> keys;bool found=false;
    for(const auto& e:out.candidates){
        keys.emplace(e.order.discard,mode(e.order.bid));
        if(e.order==old){out.baseline=e;found=true;}
        if(better(e,out.best))out.best=e;
    }
    if(!found)throw std::logic_error("missing baseline");
    out.dd_requests=std::uint64_t(keys.size())*n;
    return out;
}
}
