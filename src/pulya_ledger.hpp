#pragma once
#include "competitive.hpp"
#include <limits>
#include <numeric>

namespace pref::pulya {
// Shared native arithmetic port of the repository's research/pulya-closure
// PoolLedger (48dccbc803f571167e4e16dbfa393fb49c500cc4).
// Raw deal settlement remains in competitive.hpp. UI/CLI integration follows
// separately; do not make a second production implementation of these rules.
using competitive::Convention;
using competitive::Ledger;
using Triple = std::array<int,3>;
using Matrix = std::array<Triple,3>;
using Thirds = std::array<std::int64_t,3>;
constexpr int default_target=20,max_target=1000000,help_rate=10,mountain_rate=10;

inline void check_profile(Convention convention) {
    if(convention!=Convention::Sochi&&convention!=Convention::Rostov&&convention!=Convention::Leningrad)
        throw std::invalid_argument("invalid convention");
}
inline void check_agreement(Convention convention,int target) {
    check_profile(convention);
    if(target<1||target>max_target)throw std::invalid_argument("invalid pool target");
}
inline int checked_int(std::int64_t n) {
    if(n<std::numeric_limits<int>::min()||n>std::numeric_limits<int>::max())
        throw std::overflow_error("pool ledger exceeds int range");
    return static_cast<int>(n);
}
inline std::int64_t sum(const Triple& values) {
    return std::accumulate(values.begin(),values.end(),std::int64_t{0});
}
inline void check_entry(const Ledger& ledger) {
    for(int i=0;i<3;i++) {
        if(ledger.pool[i]<0||ledger.whists[i][i]!=0)throw std::invalid_argument("invalid ledger");
        for(int w:ledger.whists[i])if(w<0)throw std::invalid_argument("negative directed whists");
    }
}
inline bool target_reached(Convention convention,int target,const Triple& points) {
    check_agreement(convention,target);
    for(int p:points)if(p<0)throw std::invalid_argument("negative pool points");
    if(convention==Convention::Leningrad)return sum(points)>=3LL*target;
    return std::all_of(points.begin(),points.end(),[target](int p){return p>=target;});
}

struct Applied {
    Ledger after,delta;
    Matrix help{};
    Triple surplus{};
};
inline Applied apply_target_deal(Convention convention,int target,int first,const Ledger& before,const Ledger& raw) {
    check_agreement(convention,target);check_entry(before);check_entry(raw);
    if(first<0||first>2||target_reached(convention,target,before.pool))
        throw std::logic_error("closed pool or invalid first hand");
    Applied result;
    result.after=before;
    auto& [p,m,w]=result.after;
    for(int i=0;i<3;i++) {
        if(before.mountain[i]<0||(convention!=Convention::Leningrad&&p[i]>target))
            throw std::invalid_argument("invalid open ledger");
        m[i]=checked_int(std::int64_t{m[i]}+raw.mountain[i]);
        if(m[i]<0)throw std::invalid_argument("negative open mountain");
        for(int k=0;k<3;k++)w[i][k]=checked_int(std::int64_t{w[i][k]}+raw.whists[i][k]);
    }
    // Process simultaneous awards from first hand clockwise. Fill own pool,
    // then highest open opponent, with clockwise ties from the award owner.
    for(int n=0;n<3;n++) {
        const int i=(first+n)%3;
        int remaining=raw.pool[i];
        if(convention==Convention::Leningrad) {
            p[i]=checked_int(std::int64_t{p[i]}+remaining);continue;
        }
        const int own=std::min(remaining,target-p[i]);p[i]+=own;remaining-=own;
        while(remaining>0) {
            int recipient=-1;
            for(int step=1;step<3;step++) {
                const int k=(i+step)%3;
                if(p[k]<target&&(recipient<0||p[k]>p[recipient]))recipient=k;
            }
            if(recipient<0) {
                result.surplus[i]=remaining;
                m[i]=checked_int(std::int64_t{m[i]}-remaining);
                break;
            }
            const int points=std::min(remaining,target-p[recipient]);
            p[recipient]+=points;remaining-=points;
            result.help[i][recipient]+=points;
            w[i][recipient]=checked_int(std::int64_t{w[i][recipient]}+std::int64_t{help_rate}*points);
        }
    }
    auto& delta=result.delta;
    for(int i=0;i<3;i++) {
        delta.pool[i]=p[i]-before.pool[i];
        delta.mountain[i]=checked_int(std::int64_t{m[i]}-before.mountain[i]);
        for(int k=0;k<3;k++)delta.whists[i][k]=w[i][k]-before.whists[i][k];
    }
    return result;
}
struct Result {
    Thirds pool3{},mountain3{},direct3{},total3{};
    std::array<Thirds,3> pair3{};
};
inline Result calculate(Convention convention,const Ledger& ledger) {
    check_profile(convention);check_entry(ledger);
    const int pool_rate=convention==Convention::Leningrad?20:10;
    const auto p=sum(ledger.pool),m=sum(ledger.mountain);
    Result r;
    for(int i=0;i<3;i++) {
        r.pool3[i]=pool_rate*(3LL*ledger.pool[i]-p);
        r.mountain3[i]=mountain_rate*(m-3LL*ledger.mountain[i]);
        for(int k=0;k<3;k++) {
            const auto net=std::int64_t{ledger.whists[i][k]}-ledger.whists[k][i];
            r.direct3[i]+=3*net;
            r.pair3[i][k]=pool_rate*(std::int64_t{ledger.pool[i]}-ledger.pool[k])
                -mountain_rate*(std::int64_t{ledger.mountain[i]}-ledger.mountain[k])+3*net;
        }
        r.total3[i]=r.pool3[i]+r.mountain3[i]+r.direct3[i];
    }
    return r;
}
}
