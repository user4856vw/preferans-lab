#include "contract_order.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
namespace pref::competitive {
namespace {
constexpr unsigned population=184756;
void validate_view(const ContractOrderView& v){
    const auto& a=v.auction;
    if(std::popcount(v.twelve)!=12||!a.finished||a.owner<0||a.owner>=seats||
       a.first<0||a.first>=seats||a.high<0||a.high>last_bid||
       !a.contract_allowed(a.high)||a.high==misere_bid||
       static_cast<unsigned>(v.convention)>2)
        throw std::invalid_argument("invalid ordinary contract order view");
}
void validate_order(const ContractOrderView& v,const ContractOrder& o){
    if(!v.auction.contract_allowed(o.bid)||o.bid==misere_bid||
       std::popcount(o.discard)!=2||(o.discard&~v.twelve))
        throw std::invalid_argument("invalid final contract/discard");
}
Mask suit_mask(int s){return Mask(255)<<(8*s);}
void append_top(std::vector<int>& out,Mask own,Mask unknown,int s){
    for(int r=0;r<8;++r){int c=8*s+r;Mask b=bit(c);
        if(unknown&b)break;
        if(own&b)out.push_back(c);
    }
}
std::vector<Mask> worlds_for(Mask twelve,unsigned n,std::uint64_t seed){
    if(!n||n>population)throw std::invalid_argument("invalid sample count");
    std::array<int,20> cards{};int j=0;
    for(Mask m=~twelve;m;m&=m-1)cards[j++]=std::countr_zero(m);
    std::mt19937_64 rng(seed);
    std::vector<Mask> out;out.reserve(n);
    // Each independent Fisher-Yates draw gives a uniform labeled allocation.
    // Repeated allocations are allowed; independent holdout is not a census.
    for(unsigned i=0;i<n;++i){
        auto a=cards;Mask w=0;
        for(int k=0;k<10;++k){std::uniform_int_distribution<int> pick(k,19);
            std::swap(a[k],a[pick(rng)]);w|=bit(a[k]);}
        out.push_back(w);
    }return out;
}
using Key=std::pair<Mask,int>;
struct Tactical {
    std::vector<int> tricks;
    std::array<unsigned,11> hist{};
};
class Batch {
    const ContractOrderView& v;
    const std::vector<Mask> worlds;
    std::map<Key,Tactical> cache;
public:
    std::uint64_t requests=0;
    Batch(const ContractOrderView& v,unsigned n,std::uint64_t seed):v(v),worlds(worlds_for(v.twelve,n,seed)){}
    const Tactical& get(ContractOrder o){
        Key k{canonical_discard(v.twelve,o.discard),mode(o.bid)};
        auto it=cache.find(k);if(it!=cache.end())return it->second;
        o.discard=k.first;
        int lower=cash_certificate(v,o).lower();
        Tactical t;t.tricks.reserve(worlds.size());
        Position p;p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=k.second;
        p.hand[p.declarer]=v.twelve&~o.discard;
        for(Mask w:worlds){
            int x=10;
            if(lower!=10){
                p.hand[(p.declarer+1)%3]=w;p.hand[(p.declarer+2)%3]=~v.twelve&~w;
                validate(p);x=optimized(p);++requests;
            }
            if(x<lower||x>10)throw std::logic_error("DD violates cash certificate");
            ++t.hist[x];t.tricks.push_back(x);
        }return cache.emplace(k,std::move(t)).first->second;
    }
    OrderEvaluation eval(ContractOrder o){
        const auto& t=get(o);OrderEvaluation e;
        e.order=o;e.histogram=t.hist;e.guaranteed=cash_certificate(v,o).lower();
        for(int x=0;x<=10;++x)e.score3+=std::int64_t(t.hist[x])*single_whist_score3(o.bid,x,v.convention);
        return e;
    }
};
struct Bound {ContractOrder order;int tricks,lo,hi;};
Bound bound(const ContractOrderView& v,ContractOrder o){
    int l=cash_certificate(v,o).lower(),lo=1000000,hi=-1000000;
    for(int t=l;t<=10;++t){int q=single_whist_score3(o.bid,t,v.convention);lo=std::min(lo,q);hi=std::max(hi,q);}
    return {o,l,lo,hi};
}
bool tie_order(ContractOrder a,ContractOrder b){
    // Only after the strategic comparison: canonical ranks are used, not
    // raw masks of discarded honors in equivalent runs.
    if(a.bid!=b.bid)return a.bid<b.bid;
    return a.discard>b.discard;
}
bool safer(const Bound& a,const Bound& b){
    if(a.lo!=b.lo)return a.lo>b.lo;
    if(a.tricks!=b.tricks)return a.tricks>b.tricks;
    return tie_order(a.order,b.order);
}
bool better(const OrderEvaluation& a,const OrderEvaluation& b){
    if(a.score3!=b.score3)return a.score3>b.score3;
    if(a.guaranteed!=b.guaranteed)return a.guaranteed>b.guaranteed;
    return tie_order(a.order,b.order);
}
}
Mask canonical_discard(Mask twelve,Mask discard){
    if(std::popcount(twelve)!=12||std::popcount(discard)!=2||(discard&~twelve))
        throw std::invalid_argument("invalid canonical discard");
    Mask d=0;
    for(int s=0;s<4;++s){
        for(int r=0;r<8;){
            if(!(twelve&bit(8*s+r))){++r;continue;}
            int first=r;
            while(r<8&&(twelve&bit(8*s+r)))++r;
            int n=0;for(int k=first;k<r;++k)n+=bool(discard&bit(8*s+k));
            for(int k=r-n;k<r;++k)d|=bit(8*s+k);
        }
    }return d;
}
CashCertificate cash_certificate(const ContractOrderView& v,ContractOrder o){
    validate_view(v);validate_order(v,o);
    CashCertificate result;
    if(v.auction.first!=v.auction.owner)return result;
    Mask own=v.twelve&~o.discard,unknown=~v.twelve;
    int trump=mode(o.bid);
    if(trump!=no_trump){
        append_top(result.leads,own,unknown,trump);
        // Even if all outstanding trumps are on one defender, each winning
        // trump lead removes at least one while any remain. Before they
        // are all gone, side winners are NOT counted as guaranteed.
        if(result.lower()<std::popcount(unknown&suit_mask(trump)))return result;
    }
    for(int s=0;s<4;++s)if(s!=trump)append_top(result.leads,own,unknown,s);
    return result;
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
double paired_lower_bound(double mean,double lo,double hi,unsigned n,double alpha){
    if(!n||!std::isfinite(mean)||!std::isfinite(lo)||!std::isfinite(hi)||lo>hi||
        mean<lo-1e-8||mean>hi+1e-8||!(alpha>0&&alpha<1))
        throw std::invalid_argument("invalid paired confidence bound");
    return std::max(lo,mean-(hi-lo)*std::sqrt(std::log(1/alpha)/(2*n)));
}
std::vector<OrderEvaluation> evaluate_orders(const ContractOrderView& v,const std::vector<ContractOrder>& orders,unsigned n,std::uint64_t seed){
    validate_view(v);for(auto o:orders)validate_order(v,o);
    Batch batch(v,n,seed);std::vector<OrderEvaluation> out;
    for(auto o:orders)out.push_back(batch.eval(o));
    return out;
}
OrderSearch search_order(const ContractOrderView& v,OrderConfig cfg,std::uint64_t seed){
    validate_view(v);
    if(!cfg.discovery||!cfg.confirmation||cfg.discovery>population||cfg.confirmation>population||
       !(cfg.alpha>0&&cfg.alpha<1))throw std::invalid_argument("invalid search budget");
    OrderSearch out;
    out.baseline={v.auction.high,discard_bot(v.twelve,v.auction.high,seed)};
    auto baseline=bound(v,out.baseline);
    std::set<std::pair<int,Mask>> unique;
    std::vector<Bound> bounds;
    for(Mask a=v.twelve;a;a&=a-1)for(Mask c=a&(a-1);c;c&=c-1){
        Mask d=bit(std::countr_zero(a))|bit(std::countr_zero(c));
        auto canon=canonical_discard(v.twelve,d);
        for(int b=0;b<=last_bid;++b)if(v.auction.contract_allowed(b)){
            ++out.legal_orders;
            if(unique.emplace(b,canon).second)bounds.push_back(bound(v,{b,canon}));
        }
    }
    if(bounds.empty())throw std::logic_error("no legal order");
    out.equivalence_orders=bounds.size();
    auto anchor=bounds.front();int global_hi=anchor.hi;
    for(auto b:bounds){if(safer(b,anchor))anchor=b;global_hi=std::max(global_hi,b.hi);}
    // The fallback may replace the old heuristic only by provable weak
    // dominance, otherwise retain it (canonicalizing equivalent cards).
    Bound fallback=baseline;
    fallback.order.discard=canonical_discard(v.twelve,fallback.order.discard);
    if(anchor.lo>=baseline.hi)fallback=anchor;
    out.fallback=fallback.order;out.chosen=fallback.order;out.chosen_lower=fallback.tricks;
    out.challenger=anchor.order;
    for(auto b:bounds)if(b.hi<anchor.lo)++out.dominated_orders;
    if(anchor.lo>=global_hi){
        out.chosen=out.fallback=anchor.order;out.chosen_lower=anchor.tricks;
        out.proven_optimum=true;return out;
    }
    std::mt19937_64 rng(seed);
    Batch discovery(v,cfg.discovery,rng());out.discovery_worlds=cfg.discovery;
    auto best=discovery.eval(fallback.order);
    for(auto b:bounds){
        if(b.hi<anchor.lo)continue;
        // Exact financial domination by a known lower bound, including ties,
        // is not a reason to take a speculative alternative.
        auto e=discovery.eval(b.order);out.discovery.push_back(e);
        if(better(e,best))best=e;
    }
    out.dd_requests=discovery.requests;out.challenger=best.order;
    if(best.order==fallback.order)return out;
    auto cb=bound(v,best.order);
    if(cb.lo>fallback.hi){
        out.chosen=cb.order;out.chosen_lower=cb.tricks;return out;
    }
    // One fixed challenger, selected before independent confirmation.
    // Paired same-world scores. No reuse of confirmation for selection.
    Batch confirmation(v,cfg.confirmation,rng());
    auto& a=confirmation.get(best.order);auto& b=confirmation.get(fallback.order);
    std::int64_t sum=0;
    for(unsigned i=0;i<cfg.confirmation;++i)
        sum+=single_whist_score3(best.order.bid,a.tricks[i],v.convention)-
             single_whist_score3(fallback.order.bid,b.tricks[i],v.convention);
    out.confirmation_worlds=cfg.confirmation;out.dd_requests+=confirmation.requests;
    out.confirmation_delta3=double(sum)/cfg.confirmation;
    out.confirmation_lcb3=paired_lower_bound(out.confirmation_delta3,cb.lo-fallback.hi,cb.hi-fallback.lo,cfg.confirmation,cfg.alpha);
    if(out.confirmation_lcb3>0){out.confirmed=true;out.chosen=best.order;out.chosen_lower=cb.tricks;}
    return out;
}
}
