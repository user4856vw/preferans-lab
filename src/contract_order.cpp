#include "decision_control.hpp"
#include "contract_order.hpp"
#include "hybrid_suit.hpp"
#include <algorithm>
#include <limits>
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
        decision_checkpoint();auto a=cards;Mask w=0;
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
    std::vector<Mask> worlds;
    std::map<Key,Tactical> cache;
public:
    std::uint64_t requests=0;
    Batch(const ContractOrderView& v,unsigned n,std::uint64_t seed):v(v),worlds(worlds_for(v.twelve,n,seed)){}
    Batch(const ContractOrderView& v,std::vector<Mask> draws):v(v),worlds(std::move(draws)){}
    void extend(unsigned n,std::uint64_t seed){
        auto more=worlds_for(v.twelve,n,seed);worlds.insert(worlds.end(),more.begin(),more.end());
    }
    const Tactical& get(ContractOrder o){
        Key k{canonical_discard(v.twelve,o.discard),mode(o.bid)};
        auto& t=cache[k];if(t.tricks.size()==worlds.size())return t;
        o.discard=k.first;
        int lower=cash_certificate(v,o).lower();
        t.tricks.reserve(worlds.size());
        Position p;p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=k.second;
        p.hand[p.declarer]=v.twelve&~o.discard;
        for(std::size_t i=t.tricks.size();i<worlds.size();++i){
            decision_checkpoint();Mask w=worlds[i];int x=10;
            if(lower!=10){
                p.hand[(p.declarer+1)%3]=w;p.hand[(p.declarer+2)%3]=~v.twelve&~w;
                validate(p);x=optimized(p);++requests;decision_advance();
            }
            if(x<lower||x>10)throw std::logic_error("DD violates cash certificate");
            ++t.hist[x];t.tricks.push_back(x);
        }return t;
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
// Range of a paired difference: when tactical positions are identical
// (same trump and canonical hand), both payoff functions see the SAME t.
// Otherwise use the proven individual ranges, never a sample min/max.
std::pair<int,int> difference_range(const ContractOrderView& v,Bound a,Bound b){
    if(mode(a.order.bid)==mode(b.order.bid)&&
       canonical_discard(v.twelve,a.order.discard)==canonical_discard(v.twelve,b.order.discard)){
        int lo=std::numeric_limits<int>::max(),hi=std::numeric_limits<int>::min();
        for(int t=std::max(a.tricks,b.tricks);t<=10;++t){
            int d=single_whist_score3(a.order.bid,t,v.convention)-single_whist_score3(b.order.bid,t,v.convention);
            lo=std::min(lo,d);hi=std::max(hi,d);
        }
        return {lo,hi};
    }return {a.lo-b.hi,a.hi-b.lo};
}
PairedScores differences(const ContractOrderView& v,Batch& batch,ContractOrder a,ContractOrder b){
    const auto& x=batch.get(a).tricks;const auto& y=batch.get(b).tricks;
    PairedScores r;r.n=x.size();r.minimum=std::numeric_limits<int>::max();r.maximum=std::numeric_limits<int>::min();
    if(!r.n||x.size()!=y.size())throw std::logic_error("invalid paired batch");
    double m=0,ss=0;unsigned i=0;
    for(int t:x){
        int d=single_whist_score3(a.bid,t,v.convention)-single_whist_score3(b.bid,y[i],v.convention);
        ++i;double z=d-m;m+=z/i;ss+=z*(d-m);
        r.minimum=std::min(r.minimum,d);r.maximum=std::max(r.maximum,d);
        if(d<0)++r.negative;else if(d>0)++r.positive;else ++r.zero;
    }
    r.mean=m;r.variance=r.n>1?std::max(0.0,ss/(r.n-1)):0;return r;
}
// Both relevant trump denominations first; otherwise longest known suits,
// ties in fixed suit order. Only actor-local input; frozen before draws.
std::pair<int,int> audit_suits(const ContractOrderView& v,ContractOrder a,ContractOrder b){
    std::vector<int> s;
    auto add=[&](int x){if(x<4&&std::find(s.begin(),s.end(),x)==s.end())s.push_back(x);};
    add(mode(a.bid));add(mode(b.bid));
    std::array<int,4> order{0,1,2,3};
    std::stable_sort(order.begin(),order.end(),[&](int x,int y){
        return std::popcount(v.twelve&suit_mask(x))>std::popcount(v.twelve&suit_mask(y));});
    for(int x:order)add(x);
    return {s[0],s[1]};
}
// Enumerate exactly once, grouping the labeled allocations by two chosen
// suit counts. This includes every possible 4-0, 3-0 etc. split and their
// combinations. No conditioning on observed opponent behavior.
std::map<std::pair<int,int>,std::vector<Mask>> audit_support(Mask twelve,int s,int t){
    std::array<int,20> cards{};int j=0;
    for(Mask m=~twelve;m;m&=m-1)cards[j++]=std::countr_zero(m);
    std::map<std::pair<int,int>,std::vector<Mask>> groups;
    // Gosper's enumeration of exactly ten selected indices, not all 2^20.
    for(unsigned a=(1u<<10)-1;a<(1u<<20);){
        decision_checkpoint();
        Mask w=0;for(unsigned q=a;q;q&=q-1)w|=bit(cards[std::countr_zero(q)]);
        groups[{std::popcount(w&suit_mask(s)),std::popcount(w&suit_mask(t))}].push_back(w);
        unsigned c=a&(~a+1),r=a+c;a=(((r^a)>>2)/c)|r;
    }
    return groups;
}
void validate_config(OrderConfig cfg){
    if(!cfg.discovery||!cfg.confirmation||cfg.discovery>population||cfg.confirmation>population||
       !cfg.comparison||cfg.comparison>population||!cfg.hierarchy_confirmation||cfg.hierarchy_confirmation>population||!cfg.audit_min||cfg.audit_min>population||cfg.audit_proportional>population||
       !(cfg.alpha>0&&cfg.alpha<1))throw std::invalid_argument("invalid search budget");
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
double empirical_bernstein_lower(double mean,double variance,double lo,double hi,unsigned n,double alpha){
    if(!std::isfinite(variance)||variance<0)throw std::invalid_argument("invalid paired variance");
    // Shared validation and safe fallback for singleton samples.
    double h=paired_lower_bound(mean,lo,hi,n,alpha);
    if(n==1||lo==hi)return h;
    double logterm=std::log(2/alpha);
    return std::max(lo,mean-std::sqrt(2*variance*logterm/n)-7*(hi-lo)*logterm/(3*(n-1)));
}
PairedScores paired_scores(const ContractOrderView& v,ContractOrder a,ContractOrder b,unsigned n,std::uint64_t seed){
    validate_view(v);validate_order(v,a);validate_order(v,b);
    Batch batch(v,n,seed);return differences(v,batch,a,b);
}
namespace {
Confirmation uniform_confirmation(const ContractOrderView& v,ContractOrder a,ContractOrder b,
    Batch& uniform,double alpha,bool compare_levels,double level_alpha){
    auto ab=bound(v,a),bb=bound(v,b);auto [lo,hi]=difference_range(v,ab,bb);
    Confirmation r;r.theoretical_lo=lo;r.theoretical_hi=hi;
    r.uniform=differences(v,uniform,a,b);
    if(r.uniform.minimum<lo||r.uniform.maximum>hi)throw std::logic_error("paired range violated");
    r.old_hoeffding=paired_lower_bound(r.uniform.mean,ab.lo-bb.hi,ab.hi-bb.lo,r.uniform.n,alpha);
    r.tight_hoeffding=paired_lower_bound(r.uniform.mean,lo,hi,r.uniform.n,alpha);
    // Only Bernstein is used for statistical acceptance. The other bounds
    // are diagnostics: choosing the maximum without error allocation would
    // inflate the false-acceptance probability.
    r.bernstein=empirical_bernstein_lower(r.uniform.mean,r.uniform.variance,lo,hi,r.uniform.n,alpha);
    // Final sample may veto a frozen challenger, but NEVER select a new
    // one. Same tactical key => no extra solver calls for other levels.
    // Bonferroni over all legal same-denomination alternatives; conditional
    // on selection, each comparison has an independent final sample.
    if(compare_levels){
        unsigned count=0;
        for(int k=0;k<=last_bid;++k)if(k!=a.bid&&v.auction.contract_allowed(k)&&mode(k)==mode(a.bid))++count;
        for(int k=0;k<=last_bid;++k)if(k!=a.bid&&v.auction.contract_allowed(k)&&mode(k)==mode(a.bid)){
            ContractOrder other{k,a.discard};auto d=differences(v,uniform,other,a);
            auto [l,h]=difference_range(v,bound(v,other),ab);
            double lcb=empirical_bernstein_lower(d.mean,d.variance,l,h,d.n,level_alpha);
            r.level_comparisons.push_back({k,d.mean,lcb});
            if(lcb>0)r.level_veto=true;
        }
    }
    return r;
}
void audit_confirmation(const ContractOrderView& v,ContractOrder a,ContractOrder b,OrderConfig cfg,
    std::uint64_t audit_seed,Confirmation& r){
    decision_phase(DecisionPhase::audit);
    auto [lo,hi]=difference_range(v,bound(v,a),bound(v,b));
    auto [s,t]=audit_suits(v,a,b);r.first_suit=s;r.second_suit=t;
    auto groups=audit_support(v.twelve,s,t);std::mt19937_64 rng(audit_seed);
    unsigned total=0;
    for(auto& [key,worlds]:groups){
        unsigned size=worlds.size();total+=size;
        // Exact inclusion of every feasible stratum. Proportional part plus
        // a minimum per stratum; census small strata rather than resample.
        unsigned n=std::min(size,cfg.audit_min+static_cast<unsigned>((std::uint64_t(cfg.audit_proportional)*size+population-1)/population));
        std::vector<Mask> draws;draws.reserve(n);
        for(unsigned i=0;i<n;++i){std::uniform_int_distribution<unsigned> pick(i,size-1);
            std::swap(worlds[i],worlds[pick(rng)]);draws.push_back(worlds[i]);}
        Batch batch(v,std::move(draws));auto d=differences(v,batch,a,b);
        if(d.minimum<lo||d.maximum>hi)throw std::logic_error("audit range violated");
        r.strata.push_back({key.first,key.second,size,n,d});r.audit_worlds+=n;r.dd_requests+=batch.requests;
        r.weighted_audit_mean+=double(size)/population*d.mean;
        r.weighted_audit_downside+=double(size)/population*d.negative/n;
    }
    if(total!=population||r.strata.empty())throw std::logic_error("incomplete stratum population");
    r.accepted=r.bernstein>0&&r.weighted_audit_mean>0;
}
}
Confirmation confirm_orders(const ContractOrderView& v,ContractOrder a,ContractOrder b,OrderConfig cfg,std::uint64_t seed,std::uint64_t audit_seed,bool compare_levels){
    validate_view(v);validate_config(cfg);validate_order(v,a);validate_order(v,b);
    if(seed==audit_seed)throw std::invalid_argument("audit must use a separate seed");
    unsigned count=0;
    if(compare_levels)for(int k=0;k<=last_bid;++k)if(k!=a.bid&&v.auction.contract_allowed(k)&&mode(k)==mode(a.bid))++count;
    Batch uniform(v,cfg.confirmation,seed);
    auto r=uniform_confirmation(v,a,b,uniform,cfg.alpha,compare_levels,count?cfg.alpha/count:cfg.alpha);
    r.dd_requests=uniform.requests;
    audit_confirmation(v,a,b,cfg,audit_seed,r);
    return r;
}
std::vector<OrderEvaluation> evaluate_orders(const ContractOrderView& v,const std::vector<ContractOrder>& orders,unsigned n,std::uint64_t seed){
    validate_view(v);for(auto o:orders)validate_order(v,o);
    Batch batch(v,n,seed);std::vector<OrderEvaluation> out;
    for(auto o:orders)out.push_back(batch.eval(o));
    return out;
}
static OrderSearch search_impl(const ContractOrderView& v,OrderConfig cfg,std::uint64_t seed,int revision){
    bool comparative=revision>=4;
    validate_view(v);
    validate_config(cfg);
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
    out.challenger=out.discovery_winner=anchor.order;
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
    out.dd_requests=discovery.requests;out.challenger=out.discovery_winner=best.order;
    if(comparative){
        // Freeze the shortlist before independent comparison. Keep the
        // best discovered tactical key for EACH legal bid, not just the
        // global winner, and the fallback key. Evaluate every legal level
        // on every retained key, unless already deductively dominated.
        std::map<int,OrderEvaluation> per_bid;
        for(auto e:out.discovery){
            auto it=per_bid.find(e.order.bid);
            if(it==per_bid.end()||better(e,it->second))per_bid[e.order.bid]=e;
        }
        std::set<Key> keys;
        for(auto& [b,e]:per_bid)keys.emplace(e.order.discard,mode(b));
        keys.emplace(fallback.order.discard,mode(fallback.order.bid));
        out.comparison_keys=keys.size();
        Batch comparison(v,cfg.comparison,rng());out.comparison_worlds=cfg.comparison;
        best=comparison.eval(fallback.order);
        for(auto b:bounds){
            if(b.hi<anchor.lo||!keys.contains({b.order.discard,mode(b.order.bid)}))continue;
            auto e=comparison.eval(b.order);out.comparison.push_back(e);
            if(better(e,best))best=e;
        }
        out.comparison_requests=comparison.requests;out.dd_requests+=comparison.requests;
        out.challenger=best.order;
        if(revision>=5){
            // Freeze the entire positive-mean comparative family before
            // seeing any final worlds. Exclude only the fallback itself and
            // nonpositive comparative means. Retain all shortlisted levels
            // and discards, not merely the winner per bid.
            struct Ranked {OrderEvaluation e;double mean,lcb;};
            std::vector<Ranked> family;
            auto base=comparison.eval(fallback.order);
            for(auto e:out.comparison)
                if(e.order!=fallback.order&&e.score3>base.score3)
                    family.push_back({e,0,0});
            out.hierarchy_candidates=family.size();
            if(family.empty()){out.challenger=fallback.order;return out;}
            // Equal Bonferroni allocation for the frozen finite family.
            // Separate veto-family budget controls declarations that a
            // same-key level is superior; vetoes cannot inflate baseline
            // false acceptance. No adaptive draws or repeated uncorrected tests.
            double alpha=cfg.alpha/family.size();
            unsigned level_tests=0;
            for(auto& q:family)for(int k=0;k<=last_bid;++k)
                if(k!=q.e.order.bid&&v.auction.contract_allowed(k)&&mode(k)==mode(q.e.order.bid))++level_tests;
            double level_alpha=level_tests?cfg.alpha/level_tests:cfg.alpha;
            out.hierarchy_alpha=alpha;out.hierarchy_level_alpha=level_alpha;out.hierarchy_level_tests=level_tests;
            // Comparison estimates rank expected payoff; confidence bounds
            // are diagnostic here and serve as acceptance gates on the final
            // sample. Ranking by lower bounds changes the economic objective
            // and can prefer a less profitable but more certain improvement.
            for(auto& q:family){
                auto d=differences(v,comparison,q.e.order,fallback.order);
                auto [lo,hi]=difference_range(v,bound(v,q.e.order),fallback);
                q.mean=d.mean;q.lcb=empirical_bernstein_lower(d.mean,d.variance,lo,hi,d.n,alpha);
            }
            std::sort(family.begin(),family.end(),[](const Ranked& a,const Ranked& b){
                return better(a.e,b.e);
            });
            // Same final IID worlds reused across every candidate (and
            // levels sharing a tactical key). Test only until first pass;
            // family size and order are frozen, so Bonferroni remains valid.
            auto uniform_seed=rng(),audit_seed=rng();
            Batch final(v,cfg.hierarchy_confirmation,uniform_seed);
            std::mt19937_64 audit_rng(audit_seed);
            out.confirmation_worlds=cfg.hierarchy_confirmation;
            for(auto& q:family){
                auto key_seed=audit_rng();
                auto r=uniform_confirmation(v,q.e.order,fallback.order,final,alpha,true,level_alpha);
                HierarchyAttempt t;t.order=q.e.order;t.comparison_mean3=q.mean;t.comparison_lcb3=q.lcb;
                t.final_mean3=r.uniform.mean;t.final_lcb3=r.bernstein;t.level_veto=r.level_veto;
                if(r.bernstein>0&&!r.level_veto){
                    audit_confirmation(v,q.e.order,fallback.order,cfg,key_seed,r);
                    t.audited=true;t.audit_mean3=r.weighted_audit_mean;
                    out.dd_requests+=r.dd_requests;
                }
                t.accepted=r.accepted&&!r.level_veto;
                out.attempts.push_back(t);
                out.challenger=q.e.order;out.confirmation_delta3=r.uniform.mean;
                out.confirmation_lcb3=r.bernstein;out.confirmation=std::move(r);
                if(t.accepted){
                    out.confirmed=true;out.chosen=q.e.order;out.chosen_lower=bound(v,q.e.order).tricks;
                    break;
                }
            }
            out.dd_requests+=final.requests;
            return out;
        }
    }
    if(best.order==fallback.order)return out;
    auto cb=bound(v,best.order);
    if(!comparative&&cb.lo>fallback.hi){
        out.chosen=cb.order;out.chosen_lower=cb.tricks;return out;
    }
    // One fixed challenger, selected before independent confirmation.
    // Paired same-world scores. No reuse of confirmation for selection.
    auto uniform_seed=rng(),audit_seed=rng();
    out.confirmation=confirm_orders(v,best.order,fallback.order,cfg,uniform_seed,audit_seed,comparative);
    out.confirmation_worlds=cfg.confirmation;out.dd_requests+=out.confirmation.dd_requests;
    out.confirmation_delta3=out.confirmation.uniform.mean;
    out.confirmation_lcb3=out.confirmation.bernstein;
    if(out.confirmation.accepted&&!out.confirmation.level_veto){out.confirmed=true;out.chosen=best.order;out.chosen_lower=cb.tricks;}
    return out;
}
OrderSearch search_order(const ContractOrderView& v,OrderConfig cfg,std::uint64_t seed){
    return search_impl(v,cfg,seed,5);
}
OrderSearch search_order_revision3(const ContractOrderView& v,OrderConfig cfg,std::uint64_t seed){
    return search_impl(v,cfg,seed,3);
}
OrderSearch search_order_revision4(const ContractOrderView& v,OrderConfig cfg,std::uint64_t seed){
    return search_impl(v,cfg,seed,4);
}

static HybridResult hybrid_impl(const ContractOrderView& v,OrderConfig cfg,unsigned initial,std::uint64_t seed,bool adaptive){
    decision_phase(DecisionPhase::prepare);validate_view(v);validate_config(cfg);
    if(!initial||initial>cfg.discovery)throw std::invalid_argument("invalid hybrid prefix");
    HybridResult r;
    Bound base=bound(v,{v.auction.high,discard_bot(v.twelve,v.auction.high,seed)});
    std::set<std::pair<int,Mask>> unique;
    std::vector<Bound> all;
    for(Mask a=v.twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        Mask d=canonical_discard(v.twelve,bit(std::countr_zero(a))|bit(std::countr_zero(b)));
        for(int bid=0;bid<=last_bid;++bid)if(v.auction.contract_allowed(bid)&&unique.emplace(bid,d).second)
            all.push_back(bound(v,{bid,d}));
    }
    auto anchor=all.front();int hi=anchor.hi;
    for(auto b:all){if(safer(b,anchor))anchor=b;hi=std::max(hi,b.hi);}
    Bound fallback=base;fallback.order.discard=canonical_discard(v.twelve,base.order.discard);
    if(anchor.lo>=base.hi)fallback=anchor;
    r.chosen=r.fallback=r.reference=fallback.order;
    if(anchor.lo>=hi){r.chosen=r.fallback=r.reference=anchor.order;r.proven_optimum=true;return r;}
    struct Candidate {Key key;std::vector<Bound> orders;std::int64_t proxy=0;int strength=0;OrderEvaluation best;};
    std::map<Key,Candidate> candidates;
    for(auto b:all){
        if(b.hi<anchor.lo){++r.dominated;continue;}
        Key key{b.order.discard,mode(b.order.bid)};
        auto& c=candidates[key];c.key=key;c.orders.push_back(b);
    }
    Key fk{fallback.order.discard,mode(fallback.order.bid)};
    if(!candidates.contains(fk))throw std::logic_error("fallback eliminated");
    // Per-thread lazy cache: no mutable global state shared by callers.
    static thread_local hybrid::SuitTables tables;
    std::vector<Candidate*> active;
    for(auto& [key,c]:candidates){
        decision_checkpoint();auto hist=hybrid::histogram(tables,v,c.orders.front().order);
        if(std::accumulate(hist.begin(),hist.end(),std::uint64_t(0))!=population)throw std::logic_error("hybrid mass");
        c.proxy=std::numeric_limits<std::int64_t>::min();
        for(auto b:c.orders)c.proxy=std::max(c.proxy,hybrid::surrogate_score(hist,b.order.bid,v.convention));
        c.strength=strength(v.twelve&~key.first,key.second);active.push_back(&c);
    }
    r.keys=active.size();
    std::mt19937_64 rng(seed);
    decision_phase(DecisionPhase::discovery);
    Batch discovery(v,initial,rng());unsigned n=initial;
    auto dd_order=[](const Candidate* a,const Candidate* b){return better(a->best,b->best);};
    for(;;){
        for(auto c:active){
            c->best=discovery.eval(c->orders.front().order);
            for(auto b:c->orders){auto e=discovery.eval(b.order);if(better(e,c->best))c->best=e;}
        }
        std::sort(active.begin(),active.end(),dd_order);
        r.stages.push_back({n,unsigned(active.size()),r.keys-unsigned(active.size()),discovery.requests});
        if(n==cfg.discovery)break;
        // Doubling samples and halving active keys is a research resource
        // schedule, not a confidence test. Reserve fallback and best DD
        // key of each legal denomination, then interleave three rankings.
        std::vector<Candidate*> next;std::set<Key> included;
        auto add=[&](Candidate* c){if(included.insert(c->key).second)next.push_back(c);};
        add(&candidates.at(fk));std::set<int> modes;
        for(auto c:active)if(modes.insert(c->key.second).second)add(c);
        auto p=active,s=active;
        std::sort(p.begin(),p.end(),[](auto a,auto b){return a->proxy!=b->proxy?a->proxy>b->proxy:a->key<b->key;});
        std::sort(s.begin(),s.end(),[](auto a,auto b){return a->strength!=b->strength?a->strength>b->strength:a->key<b->key;});
        std::size_t target=std::max(next.size(),(active.size()+1)/2);
        // Equal turns, not calibrated coefficients; ensure the DD ordering
        // supplies first proposal, then each independent cheap ranking.
        for(std::size_t i=0;i<active.size()&&next.size()<target;++i)
            for(auto q:{active[i],p[i],s[i]})if(next.size()<target)add(q);
        if(next.size()!=target)throw std::logic_error("hybrid allocation");
        active=std::move(next);unsigned more=std::min(n,cfg.discovery-n);
        discovery.extend(more,rng());n+=more;
    }
    r.discovery_requests=discovery.requests;
    // Preserve each legal level's best discovered key (rev4 precedent)
    // and fallback, not just the leading denomination.
    std::map<int,OrderEvaluation> per_bid;
    for(auto c:active)for(auto b:c->orders){auto e=discovery.eval(b.order);
        auto i=per_bid.find(b.order.bid);if(i==per_bid.end()||better(e,i->second))per_bid[b.order.bid]=e;}
    std::set<Key> keys{fk};
    for(auto& [b,e]:per_bid)keys.emplace(e.order.discard,mode(b));
    decision_phase(DecisionPhase::comparison);
    Batch comparison(v,cfg.comparison,rng());
    std::vector<Bound> family;
    Bound reference=fallback;double support=0;
    auto lower=[&](Batch& batch,Bound a,Bound b,double alpha){
        auto d=differences(v,batch,a.order,b.order);auto [lo,hi]=difference_range(v,a,b);
        return empirical_bernstein_lower(d.mean,d.variance,lo,hi,d.n,alpha);
    };
    auto ce=comparison.eval(fallback.order);
    for(auto key:keys)for(auto b:candidates.at(key).orders){
        auto e=comparison.eval(b.order);
        if(b.order==fallback.order||e.score3<=ce.score3)continue;
        family.push_back(b);
        // A well-supported reference is only an unresolved-case anchor.
        // Comparison evidence is selection-only, never a confidence claim.
        double l=lower(comparison,b,fallback,cfg.alpha);
        if(l>support){support=l;reference=b;}
    }
    // If no positive comparison LCB, retain the baseline reference.
    r.reference=reference.order;r.comparison_requests=comparison.requests;
    if(family.empty())return r;
    r.final_orders=family.size();
    std::set<Key> final_keys{fk};
    for(auto b:family)final_keys.emplace(b.order.discard,mode(b.order.bid));
    r.final_keys=final_keys.size();
    decision_phase(DecisionPhase::confirmation);
    if(adaptive){
        // Fixed finite look schedule, independent of all final outcomes.
        // Begin at cfg.confirmation/2, double through 2*old final horizon.
        // Resource budgets are experimental, not strategic thresholds.
        unsigned max_n=std::min(population,2*cfg.hierarchy_confirmation);
        unsigned first=std::min(max_n,std::max(1u,cfg.confirmation/2));
        std::vector<unsigned> schedule{first};
        while(schedule.back()<max_n)schedule.push_back(std::min(max_n,2*schedule.back()));
        // At most the old full confirmation expense, except reserve room
        // for two-key close comparisons to reach the extended horizon.
        // Bound by tactical requests, not by elapsed time or CPU frequency.
        r.final_budget=std::max<std::uint64_t>(std::uint64_t(final_keys.size())*cfg.hierarchy_confirmation,std::uint64_t(std::min<std::size_t>(2,final_keys.size()))*max_n);
        // All lower confidence statements (two directions per candidate,
        // baseline and frozen reference) over ALL planned looks.
        // No inferiority claim for resource-deferred keys. No upper tests.
        const double alpha=cfg.alpha/(2*family.size()*schedule.size());
        struct State {Bound b;double mean=0,base=0,ref=0;unsigned n=0;};
        std::vector<State> states;
        for(auto b:family)states.push_back({b,0,-std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity(),0});
        auto key_of=[](ContractOrder o){return Key{o.discard,mode(o.bid)};};
        const Key rk=key_of(reference.order);
        std::set<Key> active=final_keys;
        auto final_seed=rng();Batch final(v,first,final_seed);
        auto eligible=[&](const State& s,bool terminal){
            return s.base>0&&(reference.order==fallback.order||s.b.order==reference.order||s.ref>0||
                (terminal&&!r.reference_confirmed));
        };
        auto best_mean=[&](bool qualified,bool terminal){
            State* best=nullptr;
            for(auto& s:states)if(s.n&&(!qualified||eligible(s,terminal))){
                if(!best||s.mean>best->mean||(s.mean==best->mean&&safer(s.b,best->b)))best=&s;
            }
            return best;
        };
        // At each planned look certify against both fixed comparators.
        // Cache each valid certificate permanently; repeated looks are
        // accounted for by the fixed Bonferroni budget.
        for(std::size_t i=0;i<schedule.size();++i){
            unsigned n=schedule[i];
            if(i)final.extend(n-schedule[i-1],rng());
            for(auto& s:states)if(active.contains(key_of(s.b.order))){
                auto d=differences(v,final,s.b.order,fallback.order);
                s.mean=d.mean;s.n=n;
                s.base=std::max(s.base,lower(final,s.b,fallback,alpha));
                s.ref=std::max(s.ref,lower(final,s.b,reference,alpha));
                if(s.b.order==reference.order&&s.base>0)r.reference_confirmed=true;
            }
            if(final.requests>r.final_budget)throw std::logic_error("confirmation budget exceeded");
            unsigned count=0;for(auto& s:states)count+=eligible(s,false);
            auto best=best_mean(false,false),safe=best_mean(true,false);
            r.looks.push_back({n,unsigned(active.size()),count,unsigned(final_keys.size()-active.size()),final.requests,alpha});
            // Stop only if the leading evaluated mean is certified, not
            // simply because any candidate beats the original fallback.
            // This is an empirical decision rule, not a proof of optimality.
            if(best&&eligible(*best,false))break;
            if(i+1==schedule.size())break;
            // Keep the comparators and all keys with an observed mean
            // exceeding the current certified alternative. All levels of
            // an active key remain available at no additional DD cost.
            // A deferred key may be better in truth; report it as unresolved.
            std::set<Key> next{fk,rk};
            for(auto& s:states)if(active.contains(key_of(s.b.order))&&(!safe||s.mean>=safe->mean))next.insert(key_of(s.b.order));
            if(safe)next.insert(key_of(safe->b.order));
            unsigned extra=schedule[i+1]-n;
            // Every retained key has its current prefix populated, except
            // comparator keys may be present only as comparators (populated
            // by differences above). This upper bound is conservative for
            // proven ten-trick keys. Never start an unaffordable checkpoint.
            if(final.requests+std::uint64_t(next.size())*extra>r.final_budget){r.budget_limited=true;break;}
            active=std::move(next);
        }
        r.final_requests=final.requests;
        std::vector<State*> qualified;
        for(auto& s:states){
            bool ok=eligible(s,true);
            if(!ok)++r.unresolved;
            r.trials.push_back({s.b.order,s.mean,s.base,s.ref,ok,false});
            if(ok)qualified.push_back(&s);
        }
        // A terminal baseline-only candidate is legal only if the fixed
        // reference was never certified. All claims remain covered.
        std::sort(qualified.begin(),qualified.end(),[](auto a,auto b){return a->mean!=b->mean?a->mean>b->mean:safer(a->b,b->b);});
        for(auto s:qualified){
            Confirmation audit;audit.bernstein=s->base;
            audit_confirmation(v,s->b.order,fallback.order,cfg,rng(),audit);
            r.audit_requests+=audit.dd_requests;bool ok=audit.accepted;
            if(ok&&r.reference_confirmed&&s->b.order!=reference.order){
                Confirmation direct;direct.bernstein=s->ref;
                audit_confirmation(v,s->b.order,reference.order,cfg,rng(),direct);
                r.audit_requests+=direct.dd_requests;ok=direct.accepted;
            }
            for(auto& t:r.trials)if(t.order==s->b.order){t.audited=true;t.accepted=ok;}
            if(ok){r.chosen=s->b.order;r.confirmed=true;break;}
        }
        return r;
    }
    Batch final(v,cfg.hierarchy_confirmation,rng());
    // Freeze reference and family before independent final sample.
    // Allocate one error budget over both kinds of directional tests.
    // A reference that fails its own baseline gate cannot be an anchor.
    const double alpha=cfg.alpha/(2*family.size());
    if(reference.order!=fallback.order)r.reference_confirmed=lower(final,reference,fallback,alpha)>0;
    struct Final {Bound b;double mean,base,ref;};
    std::vector<Final> qualified;
    for(auto b:family){
        auto d=differences(v,final,b.order,fallback.order);
        double bl=lower(final,b,fallback,alpha),rl=lower(final,b,reference,alpha);
        bool eligible=bl>0&&(!r.reference_confirmed||b.order==reference.order||rl>0);
        r.trials.push_back({b.order,d.mean,bl,rl,eligible,false});
        if(eligible)qualified.push_back({b,d.mean,bl,rl});
    }
    r.final_requests=final.requests;
    std::sort(qualified.begin(),qualified.end(),[](const Final& a,const Final& b){
        return a.mean!=b.mean?a.mean>b.mean:safer(a.b,b.b);
    });
    // Audits veto only, never create a new statistically eligible order.
    // If reference is the anchor, also audit each upgrade directly vs it.
    for(auto q:qualified){
        Confirmation audit;audit.bernstein=q.base;
        audit_confirmation(v,q.b.order,fallback.order,cfg,rng(),audit);
        r.audit_requests+=audit.dd_requests;
        bool accepted=audit.accepted;
        if(accepted&&r.reference_confirmed&&q.b.order!=reference.order){
            Confirmation direct;direct.bernstein=q.ref;
            audit_confirmation(v,q.b.order,reference.order,cfg,rng(),direct);
            r.audit_requests+=direct.dd_requests;accepted=direct.accepted;
        }
        for(auto& t:r.trials)if(t.order==q.b.order){t.audited=true;t.accepted=accepted;}
        if(accepted){r.chosen=q.b.order;r.confirmed=true;break;}
    }
    return r;
}

HybridResult search_order_hybrid(const ContractOrderView& v,OrderConfig cfg,unsigned initial,std::uint64_t seed){
    return hybrid_impl(v,cfg,initial,seed,false);
}
HybridResult search_order_hybrid_adaptive(const ContractOrderView& v,OrderConfig cfg,unsigned initial,std::uint64_t seed){
    return hybrid_impl(v,cfg,initial,seed,true);
}
}
