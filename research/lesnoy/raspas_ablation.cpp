// Research only. Production competitive.hpp is deliberately unchanged.
#include "competitive.hpp"
#include <chrono>
#include <iostream>
#include <limits>
#include <iomanip>
#include <tuple>
#include <cstdlib>
using namespace pref;
namespace c=pref::competitive;
using Clock=std::chrono::steady_clock;
using V=std::array<int,3>;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static int pop(Mask m){return std::popcount(m);}
static int first(Mask m){return std::countr_zero(m);}
static int last(Mask m){return 31-std::countl_zero(m);}
static Mask suitmask(int s){return Mask(255)<<(8*s);}

// Exact backward induction in an ISOLATED suit, with MaxN own-trick
// minimization and deterministic rank tie-break. Void seats skip the trick.
// This is an abstraction, not a proof of whole-hand play or of Lesnoy's rules.
struct LocalEntry{bool ready=false;V v{};};
static std::array<LocalEntry,65536*3> localMemo;
static unsigned localKey(const std::array<Mask,3>& h){
    unsigned k=0;for(int j=0;j<3;j++)for(Mask m=h[j];m;m&=m-1)k|=unsigned(j+1)<<(2*first(m));return k;
}
static V local(std::array<Mask,3> h,int leader);
static V localTrick(std::array<Mask,3> h,const V& order,int size,int i,int win,int rank){
    if(i==size){V v=local(h,win);++v[win];return v;}
    int actor=order[i];V best{100,100,100};
    for(Mask m=h[actor];m;m&=m-1){
        int card=first(m);auto child=h;child[actor]^=bit(card);
        V v=localTrick(child,order,size,i+1,card<rank?actor:win,std::min(rank,card));
        if(v[actor]<best[actor])best=v;
    }return best;
}
static V local(std::array<Mask,3> h,int leader){
    if(!(h[0]|h[1]|h[2]))return {};
    while(!h[leader])leader=(leader+1)%3;
    auto& e=localMemo[3*localKey(h)+leader];if(e.ready)return e.v;
    V order{};int n=0;for(int i=0;i<3;i++){int j=(leader+i)%3;if(h[j])order[n++]=j;}
    e.v=localTrick(h,order,n,0,-1,8);e.ready=true;return e.v;
}
struct Feature {int delta=0;unsigned worlds=0;};
static std::array<Feature,65536> table;
static Feature directFeature(Mask own,Mask others){
    Feature f;
    for(Mask a=others;;a=(a-1)&others){
        std::array<Mask,3> h{own,a,others^a};
        auto v0=local(h,0),v1=local(h,1),v2=local(h,2);
        f.delta+=2*v0[0]-v1[0]-v2[0];++f.worlds;
        if(!a)break;
    }return f;
}
static const Feature& feature(Mask own,Mask others){return table[(own<<8)|others];}
static void buildTable(){
    for(Mask a=1;a<256;a++)for(Mask b=0;b<256;b++)if(!(a&b))table[(a<<8)|b]=directFeature(a,b);
    // Counts, partition symmetry and singleton sanity for the lookup domain.
    for(Mask a=1;a<256;a++)for(Mask b=0;b<256;b++)if(!(a&b)){
        auto f=feature(a,b);check(f.worlds==(1u<<pop(b)),"local table support");
        check(std::abs(f.delta)<=int(2*f.worlds*pop(a)),"local table bound");
        if(!b)check(f.delta==0,"solo suit must be lead-independent");
    }
}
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
static int suitPolicy(const State& s){
    int base=c::raspas_bot(s.r);
    if(c::led_suit(s.r)>=0)return base;
    int who=s.r.p.next();Mask own=s.r.p.hand[who],unseen=~(own|s.seen|s.publicDead());
    int best=base,priority=3;
    for(int suit=0;suit<4;suit++){
        Mask a=(own>>(8*suit))&255,b=(unseen>>(8*suit))&255;if(!a)continue;
        bool good=(a&bit(last(a|b)))!=0;
        auto f=feature(a,b);
        int p=f.delta>0?2:good?1:0;
        // Lesnoy's suggested order; cash high in a nonproblematic bad suit,
        // exit low otherwise. No fitted coefficients; keep original tie rule.
        int card=8*suit+(p==0?first(a):last(a));
        if(p<priority||(p==priority&&(card%8>best%8||(card%8==best%8&&card<best)))){priority=p;best=card;}
    }
    if(priority==2)return base;
    return best;
}
// Raspas-specific uniform allocation sampler. The production contract sampler
// infers voids from first card in trick, which is invalid on talon-led tricks.
// Only public past cards, shown talon, capacities and observed voids are used.
struct Sampler{
    int actor,a,b,na,nb,n=0;Mask own,known,unseen;int ids[22]{};
    std::array<Mask,3> forbidden;std::uint64_t dp[23][11][11]{};
    explicit Sampler(const State& s){
        actor=s.r.p.next();a=(actor+1)%3;b=(actor+2)%3;
        own=s.r.p.hand[actor];known=s.publicDead();unseen=~(own|known|s.seen);
        na=pop(s.r.p.hand[a]);nb=pop(s.r.p.hand[b]);forbidden=s.voids;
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
    State at(const State& src,std::uint64_t rank)const{
        check(rank<count(),"unranking range");State s=src;s.r.p.hand={};s.r.p.hand[actor]=own;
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
// Three times net whists, using a linearized settlement conversion of
// ten whists per pool/mountain point. Direct whists alone also reported.
// The app does not yet implement complete pool closure; do not claim exact
// whole-session economic utility, especially for Leningrad pool credits.
static int direct(const c::Ledger& l,int i){
    int n=0;for(int j=0;j<3;j++)n+=l.whists[i][j]-l.whists[j][i];return n;
}
static int utility3(const c::Ledger& l,int i){
    int n=3*direct(l,i);
    for(int j=0;j<3;j++)n+=10*(l.mountain[j]-l.mountain[i]+l.pool[i]-l.pool[j]);return n;
}
static int choose(const State& s,int variant,int budget,unsigned streak,const V& hills,std::uint64_t seed){
    Mask legal=c::legal_raspas(s.r);
    if(pop(legal)==1)return first(legal);
    if(variant==0)return c::raspas_bot(s.r);
    if(variant==1)return suitPolicy(s);
    bool score=(variant==3||variant==5),suit=(variant>=4);
    int actor=s.r.p.next();Sampler sampler(s);std::mt19937_64 rng(seed);
    auto n=std::min<std::uint64_t>(budget,sampler.count());
    std::array<long long,32> totals{};
    for(std::uint64_t i=0;i<n;i++){
        auto rank=sampler.count()<=std::uint64_t(budget)?i:std::uniform_int_distribution<std::uint64_t>(0,sampler.count()-1)(rng);
        State w=sampler.at(s,rank);
        for(Mask m=legal;m;m&=m-1){
            int card=first(m);State q=w;q.play(card);
            while(q.r.played<30)q.play(suit?suitPolicy(q):c::raspas_bot(q.r));
            totals[card]+=score?utility3(c::raspas_settlement(q.r,streak,hills),actor):-q.r.tricks[actor];
        }
    }
    int best=c::raspas_bot(s.r);
    for(Mask m=legal;m;m&=m-1){int card=first(m);if(totals[card]>totals[best])best=card;}
    return best;
}
static bool allPass(const TableDeal& d,c::Convention cv,unsigned streak){
    c::Auction a(d.leader,c::leningrad(cv)?5*streak:0);
    while(!a.finished){int b=c::bid_bot(a,d.hands[a.turn]);if(b!=c::pass)return false;a.say(b);}
    return true;
}
static void selfTest(){
    c::Raspas r;r.convention=c::Convention::Rostov;
    r.tricks={1,9,0};check(direct(c::raspas_settlement(r),0)==-5,"Lesnoy passive score");
    r.tricks={2,4,4};check(direct(c::raspas_settlement(r),0)==40,"Lesnoy intercept score");
    r.convention=c::Convention::Sochi;r.tricks={2,4,4};
    check(utility3(c::raspas_settlement(r),0)==40,"Lesnoy Sochi conversion");
    for(int i=0;i<100;i++){
        State s{c::raspas(table_deal(9358201+i,i%3),static_cast<c::Convention>(i%3))};
        while(s.r.played<30){
            Sampler sampler(s);auto w=sampler.at(s,sampler.count()-1);
            for(int p=0;p<3;p++)check(pop(w.r.p.hand[p])==pop(s.r.p.hand[p]),"sample count");
            check(c::legal_raspas(w.r)==c::legal_raspas(s.r),"hidden state changed legality");
            check(suitPolicy(w)==suitPolicy(s),"suit policy hidden information leak");
            if(i<10&&s.r.played%5==0){
                for(int v=2;v<6;v++)check(choose(w,v,8,0,{},31337)==choose(s,v,8,0,{},31337),"rollout hidden information leak");
            }
            s.play(c::raspas_bot(s.r));
        }
        check(s.r.tricks[0]+s.r.tricks[1]+s.r.tricks[2]==10,"trick conservation");
    }
}
int main(int argc,char** argv){
    try{
        if(argc!=4&&argc!=6)throw std::runtime_error("usage: raspas-ablation convention cohort deals [seed_offset opponent_count]");
        int cv=std::stoi(argv[1]),cohort=std::stoi(argv[2]),deals=std::stoi(argv[3]);
        std::uint64_t offset=argc==6?std::stoull(argv[4]):0;
        int opponents=argc==6?std::stoi(argv[5]):2;
        check(cv>=0&&cv<3&&cohort>=0&&cohort<2&&deals>0&&opponents>=2&&opponents<=3,"arguments");
        auto start=Clock::now();buildTable();
        auto buildms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        std::cerr<<"lookup bytes="<<sizeof(table)<<" initialization ms="<<buildms<<" local construction cache bytes="<<sizeof(localMemo)<<"\n";
        // Paired same-input lookup vs direct split-enumeration (with local
        // subproblem memo warm). Observable checksums prevent dead-code removal.
        std::mt19937_64 timing(10201);std::vector<std::pair<Mask,Mask>> inputs;
        for(int i=0;i<100000;i++){Mask a=1+(timing()%255),b=(timing()%256)&~a;inputs.emplace_back(a,b);}
        long long aSum=0,bSum=0;start=Clock::now();
        for(auto [a,b]:inputs)aSum+=feature(a,b).delta;
        auto lookup=std::chrono::duration<double,std::milli>(Clock::now()-start).count();start=Clock::now();
        for(auto [a,b]:inputs)bSum+=directFeature(a,b).delta;
        auto computed=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        check(aSum==bSum,"lookup equivalence");std::cerr<<"lookup_ms="<<lookup<<" recompute_ms="<<computed<<" checksum="<<aSum<<"\n";
        selfTest();std::cerr<<"self-tests passed\n";
        auto convention=static_cast<c::Convention>(cv);
        std::cout<<"convention,cohort,deal,seed,hero,streak,opponent,budget,variant,t0,t1,t2,utility3,direct,us\n";
        int accepted=0;std::uint64_t serial=0;
        while(accepted<deals){
            check(serial<std::uint64_t(deals)*10000,"all-pass sampling exhaustion");
            // Disjoint reproducible cohorts; rotate seat and streak; no tuning.
            auto seed=0x9e3779b97f4a7c15ULL*(++serial+10000000ULL*cohort+100000000ULL*cv+offset);
            auto d=table_deal(seed,accepted%3);
            int hero=(accepted/3)%3;unsigned streak=(accepted/9)%3;
            V hills{int(accepted%7),int((accepted/7)%7),int((accepted/49)%7)};
            if(cohort&&!allPass(d,convention,streak))continue;
            for(int opp=0;opp<opponents;opp++)for(int budget:{16,64})for(int v=0;v<6;v++){
                State s{c::raspas(d,convention)};auto begin=Clock::now();
                while(s.r.played<30){
                    int who=s.r.p.next();
                    auto decisionSeed=seed^(0x94d049bb133111ebULL*(s.r.played+1));
                    int card=who==hero?choose(s,v,budget,streak,hills,decisionSeed):
                        opp==2?choose(s,3,16,streak,hills,decisionSeed):opp==1?suitPolicy(s):c::raspas_bot(s.r);
                    s.play(card);
                }
                auto l=c::raspas_settlement(s.r,streak,hills);auto us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-begin).count();
                std::cout<<cv<<','<<cohort<<','<<accepted<<','<<seed<<','<<hero<<','<<streak<<','<<opp<<','<<budget<<','<<v<<','<<s.r.tricks[0]<<','<<s.r.tricks[1]<<','<<s.r.tricks[2]<<','<<utility3(l,hero)<<','<<direct(l,hero)<<','<<us<<'\n';
            }
            ++accepted;if(accepted%25==0){std::cout.flush();std::cerr<<"deals "<<accepted<<"/"<<deals<<" generated "<<serial<<"\n";}
        }
        std::cerr<<"completed "<<accepted<<" of "<<serial<<" generated deals\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
