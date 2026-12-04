#pragma once
#include "contract_order.hpp"
#include "decision_control.hpp"
#include <map>
#include <tuple>
#include <bit>
#include <stdexcept>
namespace pref::competitive::hybrid {
// Research only. Isolated-suit minimax: players without a card of this
// suit skip; all others follow; winner leads next round. No external
// entries, ruffs, or off-suit decisions. Stop when declarer runs out.
// Lexicographic value 2*tricks+control (last trick won with suit exhausted).
// This is an exact solution of the surrogate, NOT a full-hand bound.
using Counts=std::array<std::array<std::array<unsigned,2>,9>,9>;
using Hist=std::array<std::uint64_t,11>;
inline unsigned choose(unsigned n,unsigned k){
    if(k>n)return 0;unsigned r=1;
    for(unsigned i=1;i<=k;++i)r=r*(n-i+1)/i;
    return r;
}
inline int round_value(std::array<unsigned,3> h,int lead,int step,int best,int winner);
inline int suit_value(std::array<unsigned,3> h,int lead){
    if(!h[0])return 0;
    return round_value(h,lead,0,8,-1);
}
inline int round_value(std::array<unsigned,3> h,int lead,int step,int best,int winner){
    if(step==3){
        if(winner<0)throw std::logic_error("empty suit trick");
        if(!h[0])return 2*(winner==0)+(winner==0&&!h[1]&&!h[2]);
        return 2*(winner==0)+suit_value(h,winner);
    }
    int actor=(lead+step)%3;
    if(!h[actor])return round_value(h,lead,step+1,best,winner);
    int value=actor==0?-1:99;
    for(unsigned m=h[actor];m;m&=m-1){
        int r=std::countr_zero(m);auto q=h;q[actor]^=1u<<r;
        int x=round_value(q,lead,step+1,std::min(best,r),r<best?actor:winner);
        value=actor==0?std::max(value,x):std::min(value,x);
    }
    return value;
}
class SuitTables {
    std::map<std::tuple<unsigned,unsigned,int>,Counts> cache;
public:
    const Counts& get(unsigned own,unsigned dead,int lead){
        if(own>255||dead>255||(own&dead)||std::popcount(dead)>2||lead<0||lead>=3)
            throw std::invalid_argument("invalid suit table key");
        auto key=std::tuple{own,dead,lead};auto it=cache.find(key);
        if(it!=cache.end())return it->second;
        Counts h{};unsigned unseen=255u&~(own|dead);
        // Every labeled rank allocation exactly once, conditional on
        // opponent 1's suit count. Joint capacity weighting is later.
        for(unsigned a=unseen;;a=(a-1)&unseen){
            decision_checkpoint();int x=suit_value({own,a,unseen^a},lead);
            ++h[std::popcount(a)][x/2][x%2];
            if(!a)break;
        }
        return cache.emplace(key,h).first->second;
    }
    std::size_t size() const{return cache.size();}
};
// Exact convolution of rank-allocation counts at fixed total opponent
// capacity 10. Trump-first surrogate: when the isolated trump model
// exhausts the suit and ends with declarer winning, assume own lead
// in each side suit; otherwise use actual relative opening seat.
// This assumption is for ranking only, never for pruning or proof.
inline Hist histogram(SuitTables& tables,const ContractOrderView& v,ContractOrder o){
    if(std::popcount(v.twelve)!=12||!v.auction.contract_allowed(o.bid)||o.bid==misere_bid||
        std::popcount(o.discard)!=2||(o.discard&~v.twelve))throw std::invalid_argument("invalid hybrid order");
    int lead=(v.auction.first-v.auction.owner+3)%3,trump=mode(o.bid);
    Mask own=v.twelve&~o.discard;
    Hist result{};
    for(int control=0;control<=(trump!=no_trump);++control){
        std::array<Hist,11> dp{};dp[0][0]=1;
        for(int s=0;s<4;++s){
            int initial=(s!=trump&&control)?0:lead;
            const auto& h=tables.get((own>>(8*s))&255u,(o.discard>>(8*s))&255u,initial);
            std::array<Hist,11> next{};
            for(int j=0;j<=10;++j)for(int t=0;t<=10;++t)if(dp[j][t])
                for(int k=0;k<=8&&j+k<=10;++k)for(int x=0;x<=8&&t+x<=10;++x){
                    unsigned w=s==trump?h[k][x][control]:h[k][x][0]+h[k][x][1];
                    next[j+k][t+x]+=dp[j][t]*w;
                }
            dp=next;
        }
        for(int t=0;t<=10;++t)result[t]+=dp[10][t];
    }
    return result;
}
inline std::int64_t surrogate_score(const Hist& h,int bid,Convention c){
    std::int64_t score=0;
    for(int t=0;t<=10;++t)score+=std::int64_t(h[t])*single_whist_score3(bid,t,c);
    return score;
}
}
