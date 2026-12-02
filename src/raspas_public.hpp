#pragma once
#include "competitive.hpp"
#include <thread>
#include <exception>
#include <limits>
namespace pref::raspas_public {
namespace c=competitive;
// Only public information plus the next actor's own hand enters choose().
struct View {
    Mask own=0,seen=0;
    std::array<Mask,3> voids{};
    std::array<int,3> remaining{},tricks{};
    std::vector<int> table;
    std::array<int,2> talon{-1,-1};
    int leader=0,first=0;
    unsigned played=0;
    c::Convention convention=c::Convention::Sochi;
    int actor()const{return (leader+int(table.size()))%3;}
    bool operator==(const View&)const=default;
};
inline View public_view(const c::Raspas& r,Mask seen,const std::array<Mask,3>& voids){
    View v;v.own=r.p.hand[r.p.next()];v.seen=seen;v.voids=voids;v.tricks=r.tricks;v.table=r.p.table;
    v.leader=r.p.leader;v.first=r.first;v.played=r.played;v.convention=r.convention;
    // Hand sizes are determined by the public trick count and turn order.
    // Do not inspect even the sizes of opponents' private hands.
    for(int i=0;i<3;i++)v.remaining[i]=10-int(v.played/3)-((i-v.leader+3)%3<int(v.table.size()));
    if(!c::rostov(r.convention)){v.talon[0]=r.talon[0];if(r.played>=3)v.talon[1]=r.talon[1];}
    return v;
}
inline c::Raspas replay(const TableDeal& deal,c::Convention cv,const std::vector<int>& history,View& v){
    auto r=c::raspas(deal,cv);Mask seen=0;std::array<Mask,3> voids{};
    for(int card:history){
        int led=c::led_suit(r),who=r.p.next();
        if(led>=0&&card/8!=led)voids[who]|=Mask(255)<<(8*led);
        c::play_raspas(r,card);seen|=bit(card);
    }
    v=public_view(r,seen,voids);return r;
}
inline void require(bool b,const char* why){if(!b)throw std::invalid_argument(why);}
struct Sampler {
    View v;int a,b,na,nb,n=0;Mask known=0;std::array<int,22> cards{};
    std::uint64_t dp[23][11][11]{};
    explicit Sampler(const View& view):v(view){
        require(v.leader>=0&&v.leader<3&&v.first>=0&&v.first<3&&v.played<30&&v.table.size()==v.played%3,"invalid public raspas turn");
        int actor=v.actor();a=(actor+1)%3;b=(actor+2)%3;na=v.remaining[a];nb=v.remaining[b];
        for(int p=0;p<3;p++){
            int expected=10-int(v.played/3)-((p-v.leader+3)%3<int(v.table.size()));
            require(v.remaining[p]==expected,"invalid public hand size");
            require(v.tricks[p]>=0,"invalid public tricks");
        }
        require(v.tricks[0]+v.tricks[1]+v.tricks[2]==int(v.played/3),"invalid public trick count");
        require(std::popcount(v.own)==v.remaining[actor]&&!(v.own&(v.seen|v.voids[actor]))&&std::popcount(v.seen)==int(v.played),"invalid public own/seen");
        Mask table=0;for(int card:v.table){require(card>=0&&card<32&&!(table&bit(card))&&(v.seen&bit(card)),"invalid public table");table|=bit(card);}
        require(int(v.convention)>=0&&int(v.convention)<=2,"invalid convention");
        int reveal=c::rostov(v.convention)?0:v.played<3?1:2;
        for(int i=0;i<2;i++){
            int card=v.talon[i];if(i>=reveal){require(card==-1,"unrevealed talon supplied");continue;}
            require(card>=0&&card<32&&!(bit(card)&(known|v.own|v.seen)),"invalid public talon");known|=bit(card);
        }
        Mask unseen=~(v.own|v.seen|known);
        require(std::popcount(unseen)<=22&&std::popcount(unseen)-na-nb==2-reveal,"invalid public capacities");
        for(Mask m=unseen;m;m&=m-1)cards[n++]=std::countr_zero(m);
        dp[n][0][0]=1;
        for(int i=n-1;i>=0;i--)for(int x=0;x<=na;x++)for(int y=0;y<=nb;y++){
            if(x+y>n-i)continue;
            Mask card=bit(cards[i]);auto& k=dp[i][x][y];
            if(x&&!(v.voids[a]&card))k+=dp[i+1][x-1][y];
            if(y&&!(v.voids[b]&card))k+=dp[i+1][x][y-1];
            if(n-i>x+y)k+=dp[i+1][x][y];
        }require(count()>0,"no feasible raspas allocation");
    }
    std::uint64_t count()const{return dp[0][na][nb];}
    c::Raspas at(std::uint64_t rank)const{
        require(rank<count(),"raspas allocation rank");
        c::Raspas w;w.p.leader=v.leader;w.p.table=v.table;w.p.hand[v.actor()]=v.own;
        w.first=v.first;w.tricks=v.tricks;w.played=v.played;w.convention=v.convention;w.talon=v.talon;
        Mask dead=known;int x=na,y=nb;
        for(int i=0;i<n;i++){
            Mask card=bit(cards[i]);
            auto ca=x&&!(v.voids[a]&card)?dp[i+1][x-1][y]:0;
            auto cb=y&&!(v.voids[b]&card)?dp[i+1][x][y-1]:0;
            if(rank<ca){w.p.hand[a]|=card;--x;}
            else if((rank-=ca)<cb){w.p.hand[b]|=card;--y;}
            else{rank-=cb;dead|=card;}
        }
        require(!x&&!y&&std::popcount(dead)==2,"raspas allocation corrupt");
        if(!known)w.talon={std::countr_zero(dead),31-std::countl_zero(dead)};
        else if(v.talon[1]<0)w.talon[1]=std::countr_zero(dead&~known);
        return w;
    }
};
struct Result {
    int card=-1;unsigned worlds=0;bool exact=false;
    std::uint64_t support=0;std::array<unsigned,32> sums{};
    bool operator==(const Result&)const=default;
};
inline c::RaspasTurn actor_turn(const View& v){
    int led=v.played<6&&!c::rostov(v.convention)?v.talon[v.played/3]/8:v.table.empty()?-1:v.table[0]/8;
    return c::raspas_turn(v.own,v.table,led);
}
inline Mask legal(const View& v){return c::legal_raspas_turn(actor_turn(v));}

// Full hypothetical state belongs to the transition engine, not to a policy.
// Reproject for each simulated actor and maintain public observations after
// every move. Future richer continuations may consume View, never Raspas.
// View does not yet include a complete ordered behavioural history.
class PublicSimulation {
    c::Raspas state_;
    Mask seen_;
    std::array<Mask,3> voids_;
public:
    PublicSimulation(const c::Raspas& world,const View& start):
        state_(world),seen_(start.seen),voids_(start.voids){
        require(public_view(state_,seen_,voids_)==start,"simulation initial public view mismatch");
    }
    bool done()const{return state_.played==30;}
    c::RaspasTurn turn()const{return c::actor_turn(state_);}
    View view()const{return public_view(state_,seen_,voids_);}
    std::array<int,3> totals()const{return state_.tricks;}
    void play(int card){
        int actor=state_.p.next(),led=c::led_suit(state_);
        c::play_raspas(state_,card);
        if(led>=0&&card/8!=led)voids_[actor]|=Mask(255)<<(8*led);
        seen_|=bit(card);
    }
};
inline std::uint64_t decision_seed(std::uint64_t analysis,unsigned played){
    // Separate analysis seed supplied by caller, never the deal-generation seed.
    std::mt19937_64 rng(analysis^0xb4f292ce2ad3b73bULL);
    rng.discard(played);return rng();
}
// Optional diagnostics: joint final trick counts in absolute seat order.
// Every row is paired across legal candidates using exactly the same world.
// Illegal candidates are zero; forced moves deliberately have no outcomes.
// Values are model outcomes, not claims about optimal continuation.
struct Outcomes {
    using World=std::array<std::array<std::uint8_t,3>,32>;
    Result decision{};
    Mask evaluated=0;
    int actor=-1;
    std::vector<World> rows;
    bool operator==(const Outcomes&)const=default;
    struct Distribution {
        std::array<std::array<unsigned,11>,11> joint{}; // seat0,seat1; seat2=10-seat0-seat1
        std::array<std::array<unsigned,11>,3> marginal{};
        std::array<unsigned,3> sums{};
        bool operator==(const Distribution&)const=default;
    };
    Distribution distribution(int card)const{
        require(card>=0&&card<32&&(evaluated&bit(card)),"candidate not evaluated");
        Distribution d;
        for(const auto& row:rows){const auto& t=row[card];++d.joint[t[0]][t[1]];for(int s=0;s<3;s++){++d.marginal[s][t[s]];d.sums[s]+=t[s];}}
        return d;
    }
    // Candidate minus reference, for each absolute seat; bin 10 is equal.
    // Positive delta means more tricks, not necessarily worse settlement.
    std::array<std::array<unsigned,21>,3> paired(int card,int reference)const{
        require(card>=0&&card<32&&reference>=0&&reference<32&&(evaluated&bit(card))&&(evaluated&bit(reference)),"candidate not evaluated");
        std::array<std::array<unsigned,21>,3> d{};
        for(const auto& row:rows)for(int s=0;s<3;s++)++d[s][10+int(row[card][s])-int(row[reference][s])];
        return d;
    }
};
template<bool capture> inline Result choose_impl(const View& v,unsigned budget,std::uint64_t seed,unsigned workers,Outcomes* evidence){
    require(budget>=1&&budget<=512&&workers>=1&&workers<=4,"raspas budget/worker limit");
#ifdef __ANDROID__
    require(workers==1,"Android parallelism not yet calibrated");
#endif
    Sampler sampler(v);Mask moves=legal(v);require(moves!=0,"empty legal raspas");
    Result out;out.support=sampler.count();
    if constexpr(capture){*evidence=Outcomes{};evidence->actor=v.actor();}
    if(std::has_single_bit(moves)){out.card=std::countr_zero(moves);if constexpr(capture)evidence->decision=out;return out;}
    out.exact=out.support<=budget;out.worlds=unsigned(std::min<std::uint64_t>(out.support,budget));
    if constexpr(capture){evidence->evaluated=moves;evidence->rows.resize(out.worlds);}
    // Generate the entire world stream serially; identical for all worker counts.
    // Repeated samples retain their multiplicity, exact support is enumerated once.
    std::mt19937_64 rng(seed);std::vector<c::Raspas> worlds;worlds.reserve(out.worlds);
    for(unsigned i=0;i<out.worlds;i++)worlds.push_back(sampler.at(out.exact?i:std::uniform_int_distribution<std::uint64_t>(0,out.support-1)(rng)));
    out.card=c::raspas_greedy(actor_turn(v)); // no sampled hidden world at the root tie-break
    unsigned n=std::min(workers,out.worlds);
    std::array<std::array<unsigned,32>,4> totals{};std::array<std::exception_ptr,4> errors{};
    auto eval=[&](unsigned worker){
        try{
            for(unsigned i=worker;i<out.worlds;i+=n)for(Mask m=moves;m;m&=m-1){
                int card=std::countr_zero(m);PublicSimulation sim(worlds[i],v);sim.play(card);
                while(!sim.done())sim.play(c::raspas_greedy(sim.turn()));
                const auto t=sim.totals();
                totals[worker][card]+=t[v.actor()];
                if constexpr(capture)for(int s=0;s<3;s++)evidence->rows[i][card][s]=static_cast<std::uint8_t>(t[s]);
            }
        }catch(...){errors[worker]=std::current_exception();}
    };
    if(n==1)eval(0);
    else {
        // No vendor solver or shared transposition tables. RAII joins on errors.
        struct Joiner{
            std::vector<std::thread> threads;
            ~Joiner(){for(auto& t:threads)if(t.joinable())t.join();}
        } joiner;
        joiner.threads.reserve(n-1);
        for(unsigned i=1;i<n;i++)joiner.threads.emplace_back(eval,i);
        eval(0);
    }
    for(unsigned i=0;i<n;i++){if(errors[i])std::rethrow_exception(errors[i]);for(int card=0;card<32;card++)out.sums[card]+=totals[i][card];}
    for(Mask m=moves;m;m&=m-1){int card=std::countr_zero(m);if(out.sums[card]<out.sums[out.card])out.card=card;}
    if constexpr(capture)evidence->decision=out;
    return out;
}
inline Result choose(const View& v,unsigned budget,std::uint64_t seed,unsigned workers=1){
    return choose_impl<false>(v,budget,seed,workers,nullptr);
}
inline Outcomes outcomes(const View& v,unsigned budget,std::uint64_t seed,unsigned workers=1){
    Outcomes e;choose_impl<true>(v,budget,seed,workers,&e);return e;
}
}
