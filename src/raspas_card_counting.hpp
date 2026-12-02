#pragma once
#include "raspas_public.hpp"
namespace pref::raspas_public {
// Exact allocation counts, not behavioural probabilities or game-tree values.
// Owner 0..2 are seats; owner 3 is the talon (unplayed, dead cards).
// Already played cards have zero counts for all owners.
// Suit ranges refer to current hands, not original holdings.
// This separate, opt-in diagnostic does not change choose() or its RNG.
struct CardCounting {
    std::uint64_t support=0;
    std::array<std::array<std::uint64_t,32>,4> ownership{};
    struct Range {unsigned min=0,max=0;bool operator==(const Range&)const=default;};
    std::array<std::array<Range,4>,3> suits{};
    bool operator==(const CardCounting&)const=default;
};
inline CardCounting count_cards(const View& v){
    Sampler s(v);CardCounting out;out.support=s.count();int actor=v.actor();
    for(Mask m=v.own;m;m&=m-1)out.ownership[actor][std::countr_zero(m)]=out.support;
    for(int card:v.talon)if(card>=0)out.ownership[3][card]=out.support;
    // Forward counts of prefixes with x,y opponent slots still unfilled.
    // Multiply by the existing suffix counts to count complete allocations
    // using each candidate owner edge. Each world crosses exactly one edge
    // per unseen card.
    std::uint64_t prefix[11][11]{},next[11][11]{};
    prefix[s.na][s.nb]=1;
    auto edges=[&](int i,int x,int y,auto emit){
        Mask card=bit(s.cards[i]);
        if(x&&!(v.voids[s.a]&card)&&s.dp[i+1][x-1][y])emit(s.a,x-1,y);
        if(y&&!(v.voids[s.b]&card)&&s.dp[i+1][x][y-1])emit(s.b,x,y-1);
        if(s.n-i>x+y&&s.dp[i+1][x][y])emit(3,x,y);
    };
    for(int i=0;i<s.n;++i){
        for(auto& row:next)for(auto& cell:row)cell=0;
        for(int x=0;x<=s.na;++x)for(int y=0;y<=s.nb;++y)if(prefix[x][y]){
            edges(i,x,y,[&](int owner,int xx,int yy){
                out.ownership[owner][s.cards[i]]+=prefix[x][y]*s.dp[i+1][xx][yy];
                next[xx][yy]+=prefix[x][y];
            });
        }
        for(int x=0;x<=s.na;++x)for(int y=0;y<=s.nb;++y)prefix[x][y]=next[x][y];
    }
    require(prefix[0][0]==out.support,"card-counting support mismatch");
    // Min/max number of cards of a suit in an opponent's hand over all
    // viable suffixes. Exact extrema; no sampling or independent-card
    // approximation. Separate small passes preserve existing sampler layout.
    for(int suit=0;suit<4;++suit){
        unsigned own=std::popcount(v.own&(Mask(255)<<(8*suit)));
        out.suits[actor][suit]={own,own};
        for(int owner:{s.a,s.b}){
            CardCounting::Range ranges[23][11][11]{};
            for(int i=s.n-1;i>=0;--i)for(int x=0;x<=s.na;++x)for(int y=0;y<=s.nb;++y){
                if(!s.dp[i][x][y])continue;
                CardCounting::Range r{9,0};
                edges(i,x,y,[&](int who,int xx,int yy){
                    unsigned add=(who==owner&&s.cards[i]/8==suit);
                    auto z=ranges[i+1][xx][yy];
                    r.min=std::min(r.min,z.min+add);r.max=std::max(r.max,z.max+add);
                });
                require(r.min<=r.max,"invalid suit range");ranges[i][x][y]=r;
            }
            out.suits[owner][suit]=ranges[0][s.na][s.nb];
        }
    }
    return out;
}
}
