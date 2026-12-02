#pragma once
#include "competitive.hpp"
#include <limits>
#include <stdexcept>
namespace pref::raspas_rollout {
namespace c=competitive;
inline void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
inline int pop(Mask m){return std::popcount(m);}
inline int first(Mask m){return std::countr_zero(m);}
inline int last(Mask m){return 31-std::countl_zero(m);}
inline Mask suitmask(int s){return Mask(255)<<(8*s);}
struct State {
    c::Raspas r;Mask seen=0;std::array<Mask,3> voids{};
    Mask publicDead()const{
        if(c::rostov(r.convention))return 0;
        return bit(r.talon[0])|(r.played>=3?bit(r.talon[1]):0);
    }
    void play(int card){
        int led=c::led_suit(r),who=r.p.next();
        if(led>=0&&card/8!=led)voids[who]|=suitmask(led);
        seen|=bit(card);c::play_raspas(r,card);
        for(int i=0;i<3;i++)check(!(r.p.hand[i]&voids[i]),"void deduction invalid");
    }
};
// Value-only observer snapshot: no actual hidden holdings, deal seed or State reference.
struct PublicPosition {
    Mask own=0,seen=0,known=0;
    std::array<Mask,3> voids{};
    std::array<int,3> tricks{};
    std::vector<int> table;
    int leader=0,first=0;
    unsigned played=0;
    c::Convention convention=c::Convention::Sochi;
    std::array<int,2> revealed{-1,-1};
    int actor()const{return (leader+static_cast<int>(table.size()))%3;}
    int remaining(int who)const{
        int n=10-static_cast<int>(played/3);
        for(unsigned i=0;i<table.size();++i)if((leader+static_cast<int>(i))%3==who)--n;
        return n;
    }
    // Only the acting hand is populated until a hypothetical allocation is installed.
    c::Raspas ownView()const{
        c::Raspas r;r.p.hand={};r.p.hand[actor()]=own;r.p.leader=leader;
        r.p.table=table;r.tricks=tricks;r.first=first;r.played=played;
        r.convention=convention;r.talon=revealed;return r;
    }
};
inline PublicPosition project(const State& s){
    PublicPosition p;p.own=s.r.p.hand[s.r.p.next()];p.seen=s.seen;p.known=s.publicDead();
    p.voids=s.voids;p.tricks=s.r.tricks;p.table=s.r.p.table;p.leader=s.r.p.leader;
    p.first=s.r.first;p.played=s.r.played;p.convention=s.r.convention;
    if(!c::rostov(p.convention)){p.revealed[0]=s.r.talon[0];if(p.played>=3)p.revealed[1]=s.r.talon[1];}
    return p;
}
struct Sampler{
    int actor,a,b,na,nb,n=0;Mask own,known,unseen;int ids[22]{};
    std::array<Mask,3> forbidden;std::uint64_t dp[23][11][11]{};
    explicit Sampler(const PublicPosition& s){
        actor=s.actor();a=(actor+1)%3;b=(actor+2)%3;
        own=s.own;known=s.known;unseen=~(own|known|s.seen);
        na=s.remaining(a);nb=s.remaining(b);forbidden=s.voids;
        check(pop(unseen)<=22&&pop(unseen)-na-nb>=0&&pop(unseen)-na-nb<=2,"sampling capacities");
        for(Mask m=unseen;m;m&=m-1)ids[n++]=first(m);
        dp[n][0][0]=1;
        for(int i=n-1;i>=0;i--)for(int x=0;x<=na;x++)for(int y=0;y<=nb;y++){
            if(x+y>n-i)continue;
            Mask v=bit(ids[i]);auto& k=dp[i][x][y];
            if(x&&!(forbidden[a]&v))k+=dp[i+1][x-1][y];
            if(y&&!(forbidden[b]&v))k+=dp[i+1][x][y-1];
            if(n-i>x+y)k+=dp[i+1][x][y];
        }check(dp[0][na][nb]>0,"empty public support");
    }
    std::uint64_t count()const{return dp[0][na][nb];}
    State at(const PublicPosition& src,std::uint64_t rank)const{
        check(rank<count(),"unranking range");State s{src.ownView(),src.seen,src.voids};s.r.p.hand={};s.r.p.hand[actor]=own;
        int x=na,y=nb;Mask dead=known;
        for(int i=0;i<n;i++){
            Mask v=bit(ids[i]);auto ca=x&&!(forbidden[a]&v)?dp[i+1][x-1][y]:0;
            auto cb=y&&!(forbidden[b]&v)?dp[i+1][x][y-1]:0;
            if(rank<ca){s.r.p.hand[a]|=v;--x;}
            else if((rank-=ca)<cb){s.r.p.hand[b]|=v;--y;}
            else{rank-=cb;dead|=v;}
        }
        check(!x&&!y&&pop(dead)==2,"sample allocation");
        if(!known){s.r.talon={first(dead),last(dead)};}
        else if(pop(known)==1)s.r.talon[1]=first(dead&~known);
        check(s.publicDead()==known&&s.r.p.hand[actor]==own,"sample information changed");
        return s;
    }
};

// Every candidate uses identical sampled worlds. Actual deal seed is not an input.
struct Result{int card=-1;unsigned worlds=0;bool exact=false;std::array<unsigned,32> sum{};};
inline Result decide(const PublicPosition& s,unsigned budget,std::uint64_t analysisSeed){
    check(budget>0&&budget<=512,"invalid rollout budget");
    auto view=s.ownView();Mask legal=c::legal_raspas(view);check(legal!=0,"empty legal set");
    Result out;out.card=c::raspas_bot(view);
    if(pop(legal)==1)return out;
    int actor=s.actor();Sampler sampler(s);std::mt19937_64 rng(analysisSeed);
    out.exact=sampler.count()<=budget;out.worlds=static_cast<unsigned>(std::min<std::uint64_t>(budget,sampler.count()));
    for(unsigned i=0;i<out.worlds;i++){
        auto rank=out.exact?i:std::uniform_int_distribution<std::uint64_t>(0,sampler.count()-1)(rng);
        auto w=sampler.at(s,rank);
        for(Mask m=legal;m;m&=m-1){
            int card=first(m);auto q=w;q.play(card);
            while(q.r.played<30)q.play(c::raspas_bot(q.r));
            out.sum[card]+=q.r.tricks[actor];
        }
    }
    for(Mask m=legal;m;m&=m-1){int card=first(m);if(out.sum[card]<out.sum[out.card])out.card=card;}
    return out;
}
inline State replay(const TableDeal& d,c::Convention cv,const std::vector<int>& history){
    State s{c::raspas(d,cv)};for(int card:history)s.play(card);return s;
}
}
