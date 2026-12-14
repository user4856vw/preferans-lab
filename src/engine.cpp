#include "engine.hpp"
#include "Preferans.h"
#include "endgame.hpp"
#include "packed_endgame.hpp"
#include <bit>
#include <algorithm>
#include <stdexcept>
#include <limits>
#include <map>
#include <mutex>
#include <chrono>
#include <tuple>
#include <array>
#include <cstddef>
namespace pref {
namespace {
int pop(Mask m){return std::popcount(m);}
int suit(int c){return c/ranks;}
Mask suit_mask(int s){return Mask{255}<<(s*ranks);}
void require(bool b,const char* why){if(!b)throw std::invalid_argument(why);}
int winner(const Position& p){
    int w=0;
    for(int i=1;i<seats;++i){int a=p.table[w],b=p.table[i];
        if((suit(a)==suit(b)&&b<a)||(suit(a)!=suit(b)&&suit(b)==p.trump))w=i;
    }
    return (p.leader+w)%seats;
}
bool maximize(const Position& p){return (p.next()==p.declarer)!=p.misere;}
int brute(const Position& p){
    if(!p.hand[0]&&!p.hand[1]&&!p.hand[2])return 0;
    bool max=maximize(p);int v=max?-1:11;
    for(Mask m=legal(p);m;m&=m-1){auto [q,g]=play(p,std::countr_zero(m));int x=g+brute(q);v=max?std::max(v,x):std::min(v,x);}
    return v;
}
}
void validate(const Position& p){
    require(p.leader>=0&&p.leader<seats&&p.declarer>=0&&p.declarer<seats,"invalid player");
    require(p.trump>=0&&p.trump<=no_trump&&(!p.misere||p.trump==no_trump),"invalid contract");
    require(p.table.size()<seats,"invalid table size");
    Mask seen=0;std::array<int,seats> counts{};
    for(int i=0;i<seats;++i){require(!(seen&p.hand[i]),"duplicate card");seen|=p.hand[i];counts[i]=pop(p.hand[i]);}
    for(unsigned i=0;i<p.table.size();++i){int c=p.table[i];require(c>=0&&c<deck,"invalid card");require(!(seen&bit(c)),"duplicate table card");seen|=bit(c);++counts[(p.leader+i)%seats];}
    require(counts[0]==counts[1]&&counts[1]==counts[2]&&counts[0]<=10,"unequal hand counts");
    // Verify legality of known current-trick plays by reconstructing the hand at each play.
    for(unsigned i=1;i<p.table.size();++i){int c=p.table[i],pl=(p.leader+i)%seats;Mask h=p.hand[pl]|bit(c);Mask follow=h&suit_mask(suit(p.table[0]));Mask tr=p.trump==no_trump?0:h&suit_mask(p.trump);require(follow?(follow&bit(c)):(tr?(tr&bit(c)):true),"illegal prior play");}
}
Mask legal(const Position& p){
    Mask h=p.hand[p.next()];if(p.table.empty())return h;
    Mask f=h&suit_mask(suit(p.table[0]));if(f)return f;
    if(p.trump!=no_trump){f=h&suit_mask(p.trump);if(f)return f;}
    return h;
}
std::pair<Position,int> play(const Position& p,int c){
    require(c>=0&&c<deck&&(legal(p)&bit(c)),"illegal move");Position q=p;q.hand[q.next()]&=~bit(c);q.table.push_back(c);
    if(q.table.size()!=seats)return {q,0};
    q.leader=winner(q);q.table.clear();return {q,q.leader==q.declarer};
}
int exhaustive(const Position& p){validate(p);return brute(p);}
namespace {
// Exact canonical key: live ranks compressed within each suit, seats rotated
// relative to declarer, table cards tagged by play order. Trump kept first.
struct Canonical {
    std::array<std::uint32_t,4> suit{};
    unsigned context=0;
    bool operator==(const Canonical&)const=default;
};
Canonical canonical(const Position& p){
    Canonical k;
    for(int s=0;s<suits;++s){
        unsigned code=0;
        for(int r=0;r<ranks;++r){
            int c=s*ranks+r;unsigned owner=0;
            for(int i=0;i<seats;++i)if(p.hand[i]&bit(c))owner=1+(i+seats-p.declarer)%seats;
            for(unsigned i=0;i<p.table.size();++i)if(p.table[i]==c)owner=4+i;
            if(owner)code=(code<<3)|owner;
        }
        k.suit[s]=code;
    }
    if(p.trump!=no_trump){std::swap(k.suit[0],k.suit[p.trump]);std::sort(k.suit.begin()+1,k.suit.end());}
    else std::sort(k.suit.begin(),k.suit.end());
    k.context=(p.leader+seats-p.declarer)%seats+3*(p.misere?2:p.trump==no_trump?1:0);
    return k;
}
struct CacheEntry {Canonical key;int value=-1;};
constexpr std::size_t cache_slots=1u<<16; // bounded memory, not strategic tuning
std::array<CacheEntry,cache_slots> root_cache{};
std::timed_mutex solver_lock;
SolverMetrics metrics{};
std::array<std::shared_ptr<const PackedEndgame>,5> production_tables{};
std::size_t slot(const Canonical& k){
    std::uint64_t h=k.context+1;
    for(auto x:k.suit){h^=x+0x9e3779b97f4a7c15ULL+(h<<6)+(h>>2);}
    return h&(cache_slots-1);
}
// All probes operate on exact full-information search nodes; no real hidden
// hands enter the caller's information set. A local context is valid only
// during the synchronous solve, protected by solver_lock.
struct ProbeContext {
    const EndgameTable* legacy=nullptr;
    const PackedEndgame* three=nullptr;
    const PackedEndgame* four=nullptr;
};
int solve_locked(const Position& p,bool reuse=false,const EndgameTable* endgame=nullptr,
                 const PackedEndgame* packed=nullptr,bool production=false,
                 const std::function<void()>* check=nullptr){
    static int previous_context=-1;
    static Preferans solver(true);
    ProbeContext probe;
    probe.legacy=endgame;
    if(packed){if(packed->depth()==3)probe.three=packed;else probe.four=packed;}
    if(production){probe.three=production_tables[3].get();probe.four=production_tables[4].get();}
    solver.m_endgameContext=&probe;
    solver.m_endgameProbe=(probe.legacy||probe.three||probe.four)?+[](const void* ctx,const std::int32_t* codes,int leader,int mode,int depth,int& value){
        const auto& t=*static_cast<const ProbeContext*>(ctx);int tricks=-1;
        if(depth==3&&t.three)tricks=t.three->lookup(codes,leader,mode);
        else if(depth==4&&t.four)tricks=t.four->lookup(codes,leader,mode);
        else if(t.legacy&&depth==t.legacy->depth())tricks=t.legacy->lookup(codes,leader,mode);
        if(tricks<0)return false;
        int side=leader==0?tricks:depth-tricks;
        value=mode==2?depth-2*side:2*side-depth;return true;
    }:nullptr;
    const CARD_INDEX players[]={CARD_INDEX_NORTH,CARD_INDEX_EAST,CARD_INDEX_WEST};
    CARD_INDEX c[52]{};
    for(int i=0;i<seats;++i)for(Mask m=p.hand[i];m;m&=m-1){int k=std::countr_zero(m);c[suit(k)*13+k%ranks]=players[i];}
    for(unsigned i=0;i<p.table.size();++i){int k=p.table[i];c[suit(k)*13+k%ranks]=CARD_INDEX(players[(p.leader+i)%seats]+4);}
    // pi.h keys full relative suit codes and leader at trick boundaries.
    // Keep generations only within the same physical trump, declarer and objective.
    const int context=p.trump+5*(p.declarer+3*int(p.misere));
    solver.m_searchContext=check;
    solver.m_searchCheck=check?+[](const void* f){(*static_cast<const std::function<void()>*>(f))();}:nullptr;
    solver.m_searchNodes=0;
    auto clear_hooks=[&] {
        solver.m_endgameProbe=nullptr;
        solver.m_endgameContext=nullptr;
        solver.m_searchCheck=nullptr;
        solver.m_searchContext=nullptr;
    };
    try {
        solver.solveEstimateOnly(c,p.trump,players[p.leader],players[p.declarer],p.misere,players,!reuse||context!=previous_context);
    } catch (...) {
        // The vendor recursion unwinds without restoring its scratch state.
        // The next solve reinitializes it and advances the transposition epoch.
        previous_context=-1;
        clear_hooks();
        throw;
    }
    previous_context=context;
    clear_hooks();
    return solver.m_playerTricks;
}
}
int optimized_uncached(const Position& p){
    validate(p);if(!p.hand[0]&&!p.hand[1]&&!p.hand[2])return 0;
    std::lock_guard guard(solver_lock);++metrics.solves;return solve_locked(p);
}
int optimized_tablebase_experimental(const Position& p,const EndgameTable& table){
    validate(p);if(!p.hand[0]&&!p.hand[1]&&!p.hand[2])return 0;
    std::lock_guard guard(solver_lock);++metrics.solves;return solve_locked(p,false,&table);
}
int optimized_reuse_experimental(const Position& p){
    validate(p);if(!p.hand[0]&&!p.hand[1]&&!p.hand[2])return 0;
    std::lock_guard guard(solver_lock);++metrics.solves;return solve_locked(p,true);
}
int optimized_packed_experimental(const Position& p,const PackedEndgame& table,bool reuse){
    validate(p);if(!p.hand[0]&&!p.hand[1]&&!p.hand[2])return 0;
    std::lock_guard guard(solver_lock);++metrics.solves;return solve_locked(p,reuse,nullptr,&table);
}
void install_packed_endgame(std::shared_ptr<const PackedEndgame> table){
    if(!table||table->depth()<3||table->depth()>4)throw std::invalid_argument("invalid packed table");
    std::lock_guard guard(solver_lock);production_tables[table->depth()]=std::move(table);
    for(auto& entry:root_cache)entry.value=-1;
}
void clear_packed_endgames(){
    std::lock_guard guard(solver_lock);production_tables={};
    for(auto& entry:root_cache)entry.value=-1;
}
namespace {
int optimized_checked(const Position& p,const std::function<void()>* check){
    validate(p);
    if(!p.hand[0]&&!p.hand[1]&&!p.hand[2])return 0;
    auto key=canonical(p);
    std::unique_lock guard(solver_lock,std::defer_lock);
    if(check) {
        while(!guard.try_lock_for(std::chrono::milliseconds(5)))(*check)();
        (*check)();
    } else guard.lock();
    auto& e=root_cache[slot(key)];
    if(e.value>=0&&e.key==key){++metrics.hits;return e.value;}
    ++metrics.solves;
    int v=solve_locked(p,true,nullptr,nullptr,true,check);
    e={key,v};
    return v;
}
}
int optimized(const Position& p){return optimized_checked(p,nullptr);}
void reset_solver_metrics(bool clear_cache){
    std::lock_guard guard(solver_lock);metrics={};
    if(clear_cache)for(auto& e:root_cache)e.value=-1;
}
SolverMetrics solver_metrics(){std::lock_guard guard(solver_lock);return metrics;}
bool try_engine_diagnostics(EngineDiagnostics& out){
    std::unique_lock guard(solver_lock,std::try_to_lock);
    if(!guard.owns_lock())return false;
    EngineDiagnostics s;s.root=metrics;
    for(int depth:{3,4})if(const auto& t=production_tables[depth]){
        s.databases[depth-3]={true,t->size(),t->hits(),t->misses()};
    }
    out=s;return true;
}
std::vector<Move> evaluate(const Position& p){validate(p);std::vector<Move> out;for(Mask m=legal(p);m;m&=m-1){int c=std::countr_zero(m);auto [q,g]=play(p,c);out.push_back({c,g+optimized(q)});}return out;}
std::vector<Move> evaluate_interruptible(const Position& p,const std::function<void()>& check){
    if(!check)return evaluate(p);
    validate(p);
    std::vector<Move> out;
    for(Mask m=legal(p);m;m&=m-1){
        check();
        int c=std::countr_zero(m);
        auto [q,g]=play(p,c);
        out.push_back({c,g+optimized_checked(q,&check)});
    }
    check();
    return out;
}
std::vector<Move> evaluate_uncached(const Position& p){validate(p);std::vector<Move> out;for(Mask m=legal(p);m;m&=m-1){int c=std::countr_zero(m);auto [q,g]=play(p,c);out.push_back({c,g+optimized_uncached(q)});}return out;}
Position sample_reference(const InformationSet& x,std::mt19937_64& rng){
    require(x.observer>=0&&x.observer<seats,"invalid observer");
    require(x.leader>=0&&x.leader<seats&&x.declarer>=0&&x.declarer<seats&&x.trump>=0&&x.trump<=no_trump&&(!x.misere||x.trump==no_trump)&&x.table.size()<seats,"invalid public state");
    require(pop(x.own)==x.remaining[x.observer]&&!(x.own&x.unseen)&&!(x.own&x.forbidden[x.observer]),"invalid own cards");
    Mask seen=x.own|x.unseen;auto excluded=x.forbidden;
    for(unsigned i=0;i<x.table.size();++i){int c=x.table[i];require(c>=0&&c<deck&&!(seen&bit(c)),"invalid table");seen|=bit(c);
        if(i>0&&suit(c)!=suit(x.table[0])){int pl=(x.leader+i)%seats;excluded[pl]|=suit_mask(suit(x.table[0]));if(x.trump!=no_trump&&suit(c)!=x.trump)excluded[pl]|=suit_mask(x.trump);}}
    require(!(x.own&excluded[x.observer]),"own hand contradicts public play");
    int a=(x.observer+1)%seats,b=(x.observer+2)%seats;
    for(int k:x.remaining)require(k>=0&&k<=10,"invalid capacity");
    std::vector<int> cards;for(Mask m=x.unseen;m;m&=m-1)cards.push_back(std::countr_zero(m));
    int dead=static_cast<int>(cards.size())-x.remaining[a]-x.remaining[b];require(dead>=0&&dead<=2,"invalid unknown discard count");
    using Key=std::tuple<int,int,int>;std::map<Key,std::uint64_t> memo;
    auto count=[&](auto&& self,int i,int na,int nb)->std::uint64_t{
        int left=static_cast<int>(cards.size())-i;if(na<0||nb<0||na+nb>left)return 0;if(!left)return 1;
        Key key{i,na,nb};if(auto it=memo.find(key);it!=memo.end())return it->second;
        Mask v=bit(cards[i]);std::uint64_t n=0;
        if(!(excluded[a]&v))n+=self(self,i+1,na-1,nb);
        if(!(excluded[b]&v))n+=self(self,i+1,na,nb-1);
        if(left>na+nb)n+=self(self,i+1,na,nb);
        return memo[key]=n;
    };
    int na=x.remaining[a],nb=x.remaining[b];require(count(count,0,na,nb)>0,"no feasible deal");
    Position p{{},x.leader,x.declarer,x.trump,x.misere,x.table};p.hand[x.observer]=x.own;
    for(int i=0;i<static_cast<int>(cards.size());++i){Mask v=bit(cards[i]);auto ca=(excluded[a]&v)?0:count(count,i+1,na-1,nb);auto cb=(excluded[b]&v)?0:count(count,i+1,na,nb-1);auto total=count(count,i,na,nb);auto r=std::uniform_int_distribution<std::uint64_t>(0,total-1)(rng);if(r<ca){p.hand[a]|=v;--na;}else if(r<ca+cb){p.hand[b]|=v;--nb;}}
    validate(p);return p;
}
PreparedSampler::PreparedSampler(const InformationSet& x,const std::function<void()>& check):info(x){
    require(x.observer>=0&&x.observer<seats,"invalid observer");
    require(x.leader>=0&&x.leader<seats&&x.declarer>=0&&x.declarer<seats&&x.trump>=0&&x.trump<=no_trump&&(!x.misere||x.trump==no_trump)&&x.table.size()<seats,"invalid public state");
    require(pop(x.own)==x.remaining[x.observer]&&!(x.own&x.unseen)&&!(x.own&x.forbidden[x.observer]),"invalid own cards");
    Mask seen=x.own|x.unseen;excluded=x.forbidden;
    for(unsigned i=0;i<x.table.size();++i){int c=x.table[i];require(c>=0&&c<deck&&!(seen&bit(c)),"invalid table");seen|=bit(c);
        if(i>0&&suit(c)!=suit(x.table[0])){int pl=(x.leader+i)%seats;excluded[pl]|=suit_mask(suit(x.table[0]));if(x.trump!=no_trump&&suit(c)!=x.trump)excluded[pl]|=suit_mask(x.trump);}}
    require(!(x.own&excluded[x.observer]),"own hand contradicts public play");
    a=(x.observer+1)%seats;b=(x.observer+2)%seats;
    for(int k:x.remaining)require(k>=0&&k<=10,"invalid capacity");
    // Completing a partial trick restores one card to each seat that
    // already played. All reconstructed hands must then have equal size.
    auto before_trick=x.remaining;
    for(unsigned i=0;i<x.table.size();++i)++before_trick[(x.leader+i)%seats];
    require(before_trick[0]==before_trick[1]&&before_trick[1]==before_trick[2]&&before_trick[0]<=10,
            "unequal hand counts");
    for(Mask m=x.unseen;m;m&=m-1)cards.push_back(std::countr_zero(m));
    int dead=static_cast<int>(cards.size())-x.remaining[a]-x.remaining[b];require(dead>=0&&dead<=2,"invalid unknown discard count");

    // F(i,a,b): valid suffix allocations with capacities a,b.
    // Remaining capacity outside these seats is the discard count.
    // At most 22 unknown cards, 11 capacities per opponent; 23*11*11*8 bytes.
    count[cards.size()][0][0]=1;
    for(int i=int(cards.size())-1;i>=0;--i){
        if(check)check();
        int left=int(cards.size())-i;Mask v=bit(cards[i]);
        for(int na=0;na<=info.remaining[a];++na)for(int nb=0;nb<=info.remaining[b];++nb){
            if(na+nb>left)continue;
            std::uint64_t total=0;
            if(na&&!(excluded[a]&v))total+=count[i+1][na-1][nb];
            if(nb&&!(excluded[b]&v))total+=count[i+1][na][nb-1];
            if(left>na+nb)total+=count[i+1][na][nb];
            count[i][na][nb]=total;
        }
    }
    require(world_count()>0,"no feasible deal");
}
std::uint64_t PreparedSampler::world_count()const{return count[0][info.remaining[a]][info.remaining[b]];}
Position PreparedSampler::draw(std::mt19937_64& rng)const{
    int na=info.remaining[a],nb=info.remaining[b];
    Position p{{},info.leader,info.declarer,info.trump,info.misere,info.table};p.hand[info.observer]=info.own;
    for(int i=0;i<int(cards.size());++i){
        Mask v=bit(cards[i]);auto ca=na&&!(excluded[a]&v)?count[i+1][na-1][nb]:0;
        auto cb=nb&&!(excluded[b]&v)?count[i+1][na][nb-1]:0;
        auto total=count[i][na][nb];auto r=std::uniform_int_distribution<std::uint64_t>(0,total-1)(rng);
        if(r<ca){p.hand[a]|=v;--na;}else if(r<ca+cb){p.hand[b]|=v;--nb;}
    }
    validate(p);return p;
}
Position PreparedSampler::at(std::uint64_t rank)const{
    require(rank<world_count(),"allocation rank out of range");
    int na=info.remaining[a],nb=info.remaining[b];
    Position p{{},info.leader,info.declarer,info.trump,info.misere,info.table};p.hand[info.observer]=info.own;
    for(int i=0;i<int(cards.size());++i){
        Mask v=bit(cards[i]);auto ca=na&&!(excluded[a]&v)?count[i+1][na-1][nb]:0;
        auto cb=nb&&!(excluded[b]&v)?count[i+1][na][nb-1]:0;
        if(rank<ca){p.hand[a]|=v;--na;}
        else if((rank-=ca)<cb){p.hand[b]|=v;--nb;}
        else rank-=cb;
    }
    validate(p);return p;
}
Position sample(const InformationSet& x,std::mt19937_64& rng){return PreparedSampler(x).draw(rng);}
std::vector<Estimate> compare(const InformationSet& x,unsigned n,std::uint64_t seed){
    require(n>0,"sample count must be positive");require(x.observer==(x.leader+static_cast<int>(x.table.size()))%seats,"observer must be next to play");
    std::mt19937_64 rng(seed);PreparedSampler sampler(x);std::vector<Estimate> out;
    for(unsigned i=0;i<n;++i){auto p=sampler.draw(rng);auto moves=evaluate(p);require(!moves.empty(),"empty decision");if(i==0)for(auto m:moves)out.push_back({m.card,0,0});bool max=maximize(p);int best=max?-1:11;for(auto m:moves)best=max?std::max(best,m.tricks):std::min(best,m.tricks);for(unsigned j=0;j<moves.size();++j){out[j].mean_tricks+=moves[j].tricks;out[j].votes+=moves[j].tricks==best;}}
    for(auto& e:out)e.mean_tricks/=n;return out;
}
}
