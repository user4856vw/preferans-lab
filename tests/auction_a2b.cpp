// Reuse the frozen A2 harness without modifying it.
#define main auction_a2_original_main
#include "auction_a2.cpp"
#undef main
namespace a2b {
constexpr unsigned fresh=36, random_count=24, fresh_worlds=4, regression_worlds=12, fresh_shards=6;
constexpr std::array<unsigned,3> regressions{10,52,22};
// Reduced computational budgets only. Same alpha, audit budget, finite-look
// correction and acceptance logic. Escalate unresolved cases, not a new
// strategy threshold. This does not certify equivalence to full hybrid.
constexpr c::OrderConfig cheap_cfg{16,128,.05,4,128,128,512};
struct Item {a2::State state;int cohort;unsigned key,n;bool regression;};
std::uint64_t seeds(const Item& it,unsigned w,unsigned purpose){
    if(it.regression)return a2::seed(it.state.id,w,purpose);
    return 202612070000000ULL+std::uint64_t(it.key)*100000ULL+std::uint64_t(w)*100ULL+purpose;
}
std::vector<Item> panel(){
    // Exclude A1 holdings (and hence all A2 holdings). New uniform stream,
    // rejection only for duplicate hands and declared enrichment. Seats
    // and floors balanced within each cohort. Never select by outcome.
    std::set<Mask> used;
    for(unsigned i=0;i<60;++i)used.insert(a2::reproduce(i).own);
    std::mt19937_64 rng(202612070100000ULL);
    std::vector<Item> out;
    for(unsigned i=0;i<fresh;++i){
        int first=i%3,floor=((i/3)%2)*5;bool border=i>=random_count;
        int target=((i/6)%2)?-1:0;Mask own;
        for(unsigned tries=0;;++tries){
            check(tries<100000,"fresh cohort exhausted");own=misere_selection::candidate(rng);
            if(used.contains(own))continue;
            if(border&&(ordinary_margin(own,floor)!=target||misere_selection::rank_gaps(own,~own)<=11))continue;
            used.insert(own);break;
        }
        // Public prefix independently generated under frozen opponents.
        std::mt19937_64 hr(202612070200000ULL+i);
        out.push_back({{i,own,first,floor,floor?2u:0u,prefix(draw(own,first,hr),floor)},border?1:0,i,fresh_worlds,false});
    }
    for(unsigned id:regressions)out.push_back({a2::reproduce(id),2,100+id,regression_worlds,true});
    return out;
}
struct OrderResult {c::ContractOrder old,full,cheap;std::uint64_t full_dd=0,cheap_dd=0;double full_ms=0,cheap_ms=0;bool escalated=false;};
struct Cheap {c::ContractOrder order;bool accepted=false;std::uint64_t dd=0;double ms=0;};
Cheap lower_budget(const c::ContractOrderView& v,std::uint64_t s){
    auto start=std::chrono::steady_clock::now();
    auto r=c::search_order_hybrid_adaptive(v,cheap_cfg,4,s);
    check(r.final_requests<=r.final_budget,"cheap final budget");
    check(r.proven_optimum||r.confirmed||r.chosen==r.fallback,"cheap unconfirmed upgrade");
    return {r.chosen,r.proven_optimum||r.confirmed,r.requests(),
        std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()};
}
OrderResult orders(const c::ContractOrderView& v,const Item& it,unsigned w){
    OrderResult r;std::uint64_t dummy=0;double ms=0;
    r.old=a2::select(v,seeds(it,w,2),false,dummy,ms);
    if(v.auction.high==c::misere_bid){r.full=r.cheap=r.old;return r;}
    // Full reference and reduced-budget policy separately timed; reset
    // native solver cache before each. Thread-local suit cache may warm.
    // Alternate execution order to mitigate systematic warm-cache bias.
    Cheap q;
    auto full=[&](){reset_solver_metrics(true);r.full=a2::select(v,seeds(it,w,1),true,r.full_dd,r.full_ms);};
    auto low=[&](){reset_solver_metrics(true);q=lower_budget(v,seeds(it,w,1));};
    if((it.key+w+static_cast<int>(v.convention))%2){full();low();}else{low();full();}
    r.escalated=!q.accepted;r.cheap=r.escalated?r.full:q.order;
    // In a real deployment escalation incurs BOTH costs, no optimistic
    // subtraction of shared work. Reference reused only in this benchmark.
    r.cheap_dd=q.dd+(r.escalated?r.full_dd:0);
    r.cheap_ms=q.ms+(r.escalated?r.full_ms:0);
    check(v.auction.contract_allowed(r.cheap.bid)&&std::popcount(r.cheap.discard)==2&&!(r.cheap.discard&~v.twelve),"illegal cheap order");
    return r;
}
using Triplet=std::array<Outcome,3>; // legacy / full / cheap
using Results=std::array<Triplet,3>; // convention
Results evaluate(const TableDeal& d,const End& e,const Item& it,unsigned w,Audit& audit,unsigned& checks){
    Results r;
    if(e.a.owner<0){
        auto x=outcome(d,e,it.state.streak,a2::play_budget,seeds(it,w,3),audit,false);
        for(int co=0;co<3;++co)r[co]={x[co],x[co],x[co]};return r;
    }
    auto project=[&](const TableDeal& t,c::Convention cv){return c::ContractOrderView{t.hands[e.a.owner]|t.talon,e.a,cv};};
    std::map<std::pair<int,Mask>,Play> played;
    auto play_order=[&](c::ContractOrder o)->const Play&{
        auto k=std::pair{o.bid,o.discard};auto p=played.find(k);
        if(p==played.end())p=played.emplace(k,contract_play(d,e.a,a2::play_budget,seeds(it,w,3),audit,w==0,&o)).first;
        return p->second;
    };
    for(int co=0;co<3;++co){
        auto cv=static_cast<c::Convention>(co);auto v=project(d,cv);auto q=orders(v,it,w);
        if(!checks&&v.auction.high!=c::misere_bid){
            auto alt=d;std::swap(alt.hands[(e.a.owner+1)%3],alt.hands[(e.a.owner+2)%3]);
            check(alt.hands!=d.hands&&project(alt,cv).twelve==v.twelve,"invalid concealed replacement");
            auto z=orders(project(alt,cv),it,w);
            check(q.old==z.old&&q.full==z.full&&q.cheap==z.cheap&&q.escalated==z.escalated,"hidden substitution changed order");++checks;
        }
        auto pack=[&](const Play& p){return Outcome{scores(ledger(p,e.a.owner,cv),cv),e.a.owner,p.bid,p.whist,p.played,p.tricks};};
        r[co]={pack(play_order(q.old)),pack(play_order(q.full)),pack(play_order(q.cheap))};
        std::cout<<"B_ORDER key="<<it.key<<" world="<<w<<" co="<<co<<" owner="<<e.a.owner<<" floor="<<e.a.high
          <<" old_bid="<<q.old.bid<<" full_bid="<<q.full.bid<<" cheap_bid="<<q.cheap.bid
          <<" old_discard="<<q.old.discard<<" full_discard="<<q.full.discard<<" cheap_discard="<<q.cheap.discard
          <<" full_dd="<<q.full_dd<<" cheap_dd="<<q.cheap_dd<<" full_ms="<<q.full_ms<<" cheap_ms="<<q.cheap_ms<<" escalated="<<q.escalated<<"\n";
    }
    return r;
}
void record(const Item& it,unsigned w,int arm,const Results& rr){
    for(int co=0;co<3;++co){
        auto& r=rr[co];auto& a=r[0];auto& b=r[1];auto& q=r[2];check(a.owner==b.owner&&a.owner==q.owner,"auction changed");
        std::cout<<"B_CASE key="<<it.key<<" world="<<w<<" co="<<co<<" action="<<arm<<" owner="<<a.owner
          <<" old3="<<a.score[0]<<" full3="<<b.score[0]<<" cheap3="<<q.score[0]
          <<" own_full3="<<(a.owner==0?b.score[0]:a.score[0])<<" own_cheap3="<<(a.owner==0?q.score[0]:a.score[0])
          <<" old_bid="<<a.bid<<" full_bid="<<b.bid<<" cheap_bid="<<q.bid
          <<" old_played="<<a.played<<" full_played="<<b.played<<" cheap_played="<<q.played
          <<" old_tricks="<<(a.owner<0?-1:a.tricks[a.owner])<<" full_tricks="<<(b.owner<0?-1:b.tricks[b.owner])
          <<" cheap_tricks="<<(q.owner<0?-1:q.tricks[q.owner])<<"\n";
    }
}
void run(const Item& it){
    auto& st=it.state;BidView v{st.own,replay(st.first,st.floor,st.history)};auto aa=arms(v);
    int cont=c::last_bid+1;for(int a:aa)if(a>=0&&a!=c::misere_bid)cont=std::min(cont,a);
    check(v.auction.allowed(cont),"ordinary continuation missing");int baseline=bid(v);
    // Compare pass, cheapest legal ordinary continuation, actual baseline.
    // If baseline selects a different action, retain it as a third arm.
    std::set<int> actions{c::pass,cont,baseline};
    std::cout<<"B_HAND key="<<it.key<<" id="<<st.id<<" cohort="<<it.cohort<<" own="<<st.own<<" first="<<st.first<<" floor="<<st.floor
      <<" baseline="<<baseline<<" cont="<<cont<<" n="<<it.n<<" margin="<<ordinary_margin(st.own,st.floor)<<"\n";
    Audit audit;unsigned checks=0,rejected=0;std::set<Mask> pickups;
    std::mt19937_64 outer(seeds(it,0,0));
    for(unsigned w=0;w<it.n;++w){
        TableDeal d;unsigned tries=0;
        do{check(++tries<=100000,"conditional sampling exhausted");d=draw(st.own,st.first,outer);}while(prefix(d,st.floor)!=st.history);
        rejected+=tries-1;pickups.insert(d.talon);
        BidView x{d.hands[0],replay(st.first,st.floor,st.history)};check(x.own==v.own&&arms(x)==aa&&bid(x)==baseline,"concealed bid view changed");
        std::map<std::pair<int,int>,Results> cache;
        for(int a:actions){
            auto e=finish(d,v,a);auto k=std::pair{e.a.owner,e.a.high};
            auto p=cache.find(k);
            if(p==cache.end())p=cache.emplace(k,evaluate(d,e,it,w,audit,checks)).first;
            record(it,w,a,p->second);
        }
        std::cout<<"B_WORLD key="<<it.key<<" world="<<w<<" pickup="<<d.talon<<" tries="<<tries<<"\n";
    }
    check(audit.views==30*audit.played_games,"play census");
    std::cout<<"B_AUDIT key="<<it.key<<" n="<<it.n<<" rejected="<<rejected<<" pickups="<<pickups.size()
      <<" declaration_swaps="<<checks<<" played_games="<<audit.played_games<<" views="<<audit.views
      <<" swaps="<<audit.swaps<<" distinct="<<audit.distinct<<" raspas_views="<<audit.raspas_views<<"\n";
}
}
int main(int argc,char** argv){
    using namespace a2b;check(argc==2,"shard index");unsigned shard=std::stoul(argv[1]);check(shard<9,"shard");
    std::cout<<std::fixed<<std::setprecision(8);auto items=panel();
    for(unsigned i=0;i<items.size();++i)if((i<fresh?i%fresh_shards:fresh_shards+i-fresh)==shard)run(items[i]);
    std::cout<<"A2B_PASS\n";
}
