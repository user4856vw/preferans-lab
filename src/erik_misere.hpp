#pragma once
#include "engine.hpp"
#include <algorithm>
#include <bit>
#include <map>
#include <tuple>
#include <stdexcept>
namespace pref::research::erik_misere {
// Frozen relaxed model from the extended Erik audit. All rank allocations
// hypothetical. Defenders choose a leader each suit trick, optionally shed
// one card, and know the full suit allocation. NOT an actual-game bound.
struct Catch {
    std::map<std::tuple<unsigned,unsigned,unsigned,int>,bool> memo;
    bool solve(std::array<unsigned,3> m,int shed){
        if(!m[0]||!(m[1]|m[2]))return false;
        auto key=std::tuple{m[0],m[1],m[2],shed};auto it=memo.find(key);if(it!=memo.end())return it->second;
        bool v=false;
        for(int lead=1;lead<=2&&!v;++lead)if(m[lead])v=round(m,lead,0,8,-1,shed);
        if(shed&&!v)for(int a=1;a<=2&&!v;++a)for(unsigned k=m[a];k&&!v;k&=k-1){auto n=m;n[a]^=k&-k;v=solve(n,0);}
        memo.emplace(key,v);return v;
    }
    bool round(std::array<unsigned,3> m,int lead,int step,int top,int win,int shed){
        if(step==3)return win==0||solve(m,shed);
        int a=(lead+step)%3;if(!m[a])return round(m,lead,step+1,top,win,shed);
        for(unsigned k=m[a];k;k&=k-1){
            int r=std::countr_zero(k);auto n=m;n[a]^=1u<<r;
            bool v=round(n,lead,step+1,std::min(top,r),r<top?a:win,shed);
            if(a==0&&!v)return false;if(a!=0&&v)return true;
        }
        return a==0;
    }
};

constexpr std::uint64_t population=184756;
using SafeCounts=std::array<std::array<unsigned,9>,2>;
class Tables {
    Catch catch_;
    std::map<std::pair<unsigned,unsigned>,SafeCounts> cache;
public:
    const SafeCounts& get(unsigned own,unsigned dead){
        if(own>255||dead>255||(own&dead)||std::popcount(dead)>2)
            throw std::invalid_argument("invalid misere suit key");
        auto key=std::pair{own,dead};auto it=cache.find(key);
        if(it!=cache.end())return it->second;
        SafeCounts c{};unsigned unseen=255u&~(own|dead);
        for(unsigned a=unseen;;a=(a-1)&unseen){
            bool no=catch_.solve({own,a,unseen^a},0),one=catch_.solve({own,a,unseen^a},1);
            if(no&&!one)throw std::logic_error("shedding monotonicity");
            c[0][std::popcount(a)]+=!no;c[1][std::popcount(a)]+=!one;
            if(!a)break;
        }
        return cache.emplace(key,c).first->second;
    }
    std::size_t size()const{return cache.size();}
};
// No vulnerable suit under the specified relaxed model. Joint capacity
// correction; no independent-suit probability multiplication.
// For one-shed model this is the complement of the union of single-suit
// vulnerabilities, not an assumption of four simultaneous actual discards.
inline std::array<std::uint64_t,2> safe_mass(Tables& tables,Mask twelve,Mask discard){
    if(std::popcount(twelve)!=12||std::popcount(discard)!=2||(discard&~twelve))
        throw std::invalid_argument("invalid visible cards");
    Mask own=twelve&~discard;
    std::array<std::uint64_t,2> out{};
    for(int shed=0;shed<2;++shed){
        std::array<std::uint64_t,11> dp{};dp[0]=1;
        for(int s=0;s<4;++s){
            auto& count=tables.get((own>>(8*s))&255u,(discard>>(8*s))&255u);
            std::array<std::uint64_t,11> next{};
            for(int j=0;j<=10;++j)for(int k=0;k<=8&&j+k<=10;++k)next[j+k]+=dp[j]*count[shed][k];
            dp=next;
        }out[shed]=dp[10];
    }
    if(out[0]>population||out[1]>out[0])throw std::logic_error("invalid safe mass");
    return out;
}
}
