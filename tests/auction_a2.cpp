// A2 frozen A1 reference routines (copied from 7221093, to leave A1 immutable).
// Only explicit declaration injection added. No production bidder changes.
#include "contract_closed_harness.hpp"
#include <set>
#include <map>
#include <tuple>
#include <string>
#include <limits>
#include <numeric>
#include <type_traits>
namespace c=pref::competitive;
constexpr unsigned hands=60,worlds=12,shards=6;
struct BidView {Mask own; c::Auction auction;};
static_assert(!std::is_constructible_v<BidView,TableDeal>);
int ordinary_margin(Mask own,int floor){
    int margin=-100;
    for(int m=0;m<5;++m)margin=std::max(margin,c::strength(own,m)-(19+4*(c::level(floor)-6)));
    return margin;
}
TableDeal draw(Mask own,int first,std::mt19937_64& rng){
    std::vector<int> rest;for(Mask m=~own;m;m&=m-1)rest.push_back(std::countr_zero(m));
    check(rest.size()==22,"prebid cardinality");std::shuffle(rest.begin(),rest.end(),rng);
    TableDeal d;d.leader=first;d.hands[0]=own;
    for(int i=0;i<20;++i)d.hands[1+i%2]|=bit(rest[i]);
    for(Mask m=own;m;m&=m-1)d.own_order.push_back(std::countr_zero(m));
    for(int i=20;i<22;++i){d.talon|=bit(rest[i]);d.own_order.push_back(rest[i]);}
    check(std::popcount(d.talon)==2,"pickup");
    return d;
}
int bid(const BidView& v){return c::bid_bot(v.auction,v.own);}
std::vector<int> prefix(const TableDeal& d,int floor){
    c::Auction a(d.leader,floor);std::vector<int> calls;
    while(!a.finished&&a.turn!=0){
        auto b=bid({d.hands[a.turn],a});calls.push_back(b);a.say(b);
    }
    check(!a.finished&&a.turn==0,"first decision not reached");return calls;
}
c::Auction replay(int leader,int floor,const std::vector<int>& history){
    c::Auction a(leader,floor);for(int b:history)a.say(b);
    check(!a.finished&&a.turn==0,"bad target history");return a;
}
std::vector<int> arms(const BidView& v){
    std::vector<int> out{c::pass};
    for(int b=0;b<=c::last_bid;++b)if(b!=c::misere_bid&&v.auction.allowed(b))out.push_back(b);
    // Keep the existing policy as one arm, including misere if it chooses it.
    int baseline=bid(v);if(std::find(out.begin(),out.end(),baseline)==out.end())out.push_back(baseline);
    return out;
}
struct End {c::Auction a;std::vector<int> calls;};
End finish(const TableDeal& d,const BidView& v,int action){
    auto a=v.auction;std::vector<int> calls{action};a.say(action);
    while(!a.finished){
        int b=bid({d.hands[a.turn],a});a.say(b);calls.push_back(b);
        check(calls.size()<=80,"auction did not terminate");
    }
    return {a,calls};
}
// The trusted table constructs the view; the policy itself cannot see
// concealed hands, the unrevealed pickup, or a full Raspas state.
struct RView {Mask own;int led;std::vector<int> table;};
int raspas_move(const RView& v){
    Mask m=v.own;
    if(v.led>=0){Mask f=m&(Mask(255)<<(8*v.led));if(f)m=f;}
    int winner=-1;for(int card:v.table)if(card/8==v.led&&(winner<0||card<winner))winner=card;
    int best=-1,score=-1000;
    for(;m;m&=m-1){
        int card=std::countr_zero(m);
        bool loses=v.led>=0&&(card/8!=v.led||(winner>=0&&card>winner));
        int q=loses?100+(7-card%8):card%8;
        if(q>score){score=q;best=card;}
    }
    check(best>=0,"empty raspas view");return best;
}
struct Play {std::array<int,3> tricks{};unsigned whist=0;bool played=false;int bid=-1;Mask discard=0;};
struct Audit {std::uint64_t views=0,swaps=0,distinct=0,raspas_views=0,played_games=0;};
Play contract_play(const TableDeal& d,const c::Auction& a,unsigned budget,std::uint64_t seed,Audit& audit,bool swap,const c::ContractOrder* order=nullptr){
    Play out;out.bid=order?order->bid:a.high;
    check(a.contract_allowed(out.bid),"illegal declaration");
    // Freeze original actual post-auction policy for *both* branches.
    // No analytical or DD selector is selected by observing the real world.
    out.discard=order?order->discard:c::discard_bot(d.hands[a.owner]|d.talon,a.high,seed);
    auto initial=c::contract(d,a.owner,out.bid,out.discard),p=initial;
    if(!p.misere)for(int i=0;i<3;++i)if(i!=a.owner&&c::whist_bot(p.hand[i],out.bid))out.whist|=1u<<i;
    if(!p.misere&&!out.whist)return out; // production all-pass defence
    out.played=true;++audit.played_games;
    PublicPlay pub(d.leader,a.owner,p.trump,d.talon);
    std::vector<int> path;std::mt19937_64 rng(seed);
    for(unsigned ply=0;ply<30;++ply){
        int actor=p.next();check(actor==pub.next(),"public turn");
        auto x=pub.view(p.hand[actor],actor==a.owner?out.discard:0);x.misere=p.misere;
        auto ref=table_replay(initial,d.talon,path);
        check(same(x,table_information(ref,out.discard,false)),"public projection");++audit.views;
        auto key=rng();int card=decision(x,pub.tricks[a.owner],budget,key,DecisionPolicy::Vote);
        if(swap&&(ply==0||ply==1||ply==2||ply==9||ply==17)){
            PreparedSampler sampler(x);std::mt19937_64 ar(key^0x9e3779b97f4a7c15ULL);
            auto alt=sampler.draw(ar);audit.distinct+=alt.hand!=p.hand;ref.p=alt;
            Mask dead=pub.available&~(alt.hand[0]|alt.hand[1]|alt.hand[2]);
            auto y=table_information(ref,dead,false);
            check(same(x,y)&&decision(y,pub.tricks[a.owner],budget,key,DecisionPolicy::Vote)==card,"hidden substitution changed decision");
            ++audit.swaps;
        }
        check(legal(p)&bit(card),"illegal rollout card");p=play(p,card).first;pub.observe(card);path.push_back(card);
        check(p.leader==pub.leader&&p.table==pub.table,"public winner");
    }
    out.tricks=pub.tricks;check(std::accumulate(out.tricks.begin(),out.tricks.end(),0)==10,"trick mass");
    return out;
}
c::Ledger ledger(const Play& p,int owner,c::Convention cv){
    return c::settlement(owner,p.bid,p.whist,p.tricks,p.played,cv);
}
std::array<int,3> scores(const c::Ledger& l,c::Convention cv){
    std::array<int,3> u{};for(int i=0;i<3;++i)u[i]=score3(l,i,cv);
    check(u[0]+u[1]+u[2]==0,"non-zero-sum ledger");return u;
}
struct Outcome {std::array<int,3> score{};int owner=-1,bid=-1;unsigned whist=0;bool played=false;std::array<int,3> tricks{};};
std::array<Outcome,3> outcome(const TableDeal& d,const End& e,unsigned streak,unsigned budget,std::uint64_t seed,Audit& audit,bool swap){
    std::array<Outcome,3> out;
    if(e.a.owner>=0){
        auto p=contract_play(d,e.a,budget,seed,audit,swap);
        for(int co=0;co<3;++co){
            auto cv=static_cast<c::Convention>(co);
            out[co]={scores(ledger(p,e.a.owner,cv),cv),e.a.owner,p.bid,p.whist,p.played,p.tricks};
        }
    }else{
        // Sochi and Leningrad have identical play in current rules; Rostov
        // differs. Reuse exactly identical public-play trajectory only.
        std::array<c::Raspas,2> r{c::raspas(d,c::Convention::Sochi),c::raspas(d,c::Convention::Rostov)};
        for(auto& q:r)for(int ply=0;ply<30;++ply){
            RView v{q.p.hand[q.p.next()],c::led_suit(q),q.p.table};
            int card=raspas_move(v);check(card==c::raspas_bot(q),"raspas policy differential");
            check(c::legal_raspas(q)&bit(card),"raspas illegal");c::play_raspas(q,card);++audit.raspas_views;
        }
        for(int co=0;co<3;++co){
            auto cv=static_cast<c::Convention>(co);auto q=r[co==1];q.convention=cv;
            check(std::accumulate(q.tricks.begin(),q.tricks.end(),0)==10,"raspas trick mass");
            out[co]={scores(c::raspas_settlement(q,streak,{100,100,100}),cv),-1,-1,0,true,q.tricks};
        }
    }
    return out;
}

namespace a2 {
constexpr std::array<unsigned,8> panel{57,10,52,22,53,50,20,1};
constexpr unsigned samples=12,play_budget=16;
constexpr c::OrderConfig cfg{32,512,.05,4,128,512,2048};
struct State{unsigned id;Mask own;int first,floor;unsigned streak;std::vector<int> history;};
State reproduce(unsigned target){
    // Reconstruct the frozen A1 public state, not its evaluation worlds.
    std::mt19937_64 holdings(202612051401ULL);std::set<Mask> used;
    for(unsigned id=0;id<hands;++id){
        int first=id%3,floor=((id/3)%2)*5;bool borderline=id>=40;int m=id%2?-1:0;Mask own;
        for(unsigned tries=0;;++tries){
            check(tries<100000,"holding rejection exhausted");
            own=misere_selection::candidate(holdings);
            if(used.contains(own))continue;
            if(borderline&&(ordinary_margin(own,floor)!=m||misere_selection::rank_gaps(own,~own)<=11))continue;
            used.insert(own);break;
        }
        if(id==target){
            std::mt19937_64 history_rng(202612051402ULL+id);
            return {id,own,first,floor,floor?2u:0u,prefix(draw(own,first,history_rng),floor)};
        }
    }
    throw std::logic_error("panel id");
}
// Separate nonoverlapping seed domains for outer draw, declaration,
// discard tie and tactical analysis. No realized hidden data in a seed.
std::uint64_t seed(unsigned id,unsigned w,unsigned purpose){
    return 202612060000000ULL+std::uint64_t(id)*100000ULL+std::uint64_t(w)*100ULL+purpose;
}
c::ContractOrder select(const c::ContractOrderView& v,std::uint64_t s,bool hybrid,
    std::uint64_t& requests,double& ms){
    auto start=std::chrono::steady_clock::now();c::ContractOrder o;
    if(!hybrid||v.auction.high==c::misere_bid)o={v.auction.high,c::discard_bot(v.twelve,v.auction.high,s)};
    else{
        auto h=c::search_order_hybrid_adaptive(v,cfg,4,s);o=h.chosen;requests=h.requests();
        check(h.final_requests<=h.final_budget,"hybrid confirmation budget");
        check(h.proven_optimum||h.confirmed||h.chosen==h.fallback,"unconfirmed hybrid");
    }
    ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    check(v.auction.contract_allowed(o.bid)&&std::popcount(o.discard)==2&&!(o.discard&~v.twelve),"illegal order");
    return o;
}
struct Record{Outcome old,newer;};
using Result=std::array<Record,3>;
Result simulate(const TableDeal& d,const End& e,const State& st,unsigned w,Audit& audit,
    std::uint64_t& declaration_checks,bool& substituted){
    Result r;
    if(e.a.owner<0){
        auto x=outcome(d,e,st.streak,play_budget,seed(st.id,w,3),audit,false);
        for(int co=0;co<3;++co)r[co]={x[co],x[co]};
        return r;
    }
    // Only the trusted table knows the complete allocation. The selector
    // receives twelve visible cards and the final public auction state.
    auto project=[&](const TableDeal& t,c::Convention cv){return c::ContractOrderView{t.hands[e.a.owner]|t.talon,e.a,cv};};
    std::map<std::pair<int,Mask>,Play> played;
    auto get_play=[&](c::ContractOrder o)->const Play&{
        auto key=std::pair{o.bid,o.discard};auto it=played.find(key);
        if(it==played.end())it=played.emplace(key,contract_play(d,e.a,play_budget,seed(st.id,w,3),audit,w==0,&o)).first;
        return it->second;
    };
    for(int co=0;co<3;++co){
        auto cv=static_cast<c::Convention>(co);auto v=project(d,cv);
        std::uint64_t oldreq=0,req=0;double oldms=0,ms=0;
        auto old=select(v,seed(st.id,w,2),false,oldreq,oldms);
        auto newer=e.a.high==c::misere_bid?old:select(v,seed(st.id,w,1),true,req,ms);
        // Verify invariance for a live hybrid decision on a different
        // actual concealed allocation, not just a repeated same input.
        if(!substituted&&e.a.high!=c::misere_bid){
            auto alt=d;std::swap(alt.hands[(e.a.owner+1)%3],alt.hands[(e.a.owner+2)%3]);
            check(alt.hands!=d.hands&&project(alt,cv).twelve==v.twelve,"invalid concealed substitution");
            std::uint64_t nr=0;double nm=0;
            auto same_order=select(project(alt,cv),seed(st.id,w,1),true,nr,nm);
            check(same_order==newer&&nr==req,"hidden substitution changed declaration");
            substituted=true;++declaration_checks;
        }
        auto pack=[&](const Play& p){return Outcome{scores(ledger(p,e.a.owner,cv),cv),e.a.owner,p.bid,p.whist,p.played,p.tricks};};
        r[co]={pack(get_play(old)),pack(get_play(newer))};
        std::cout<<"A2_ORDER id="<<st.id<<" world="<<w<<" co="<<co<<" owner="<<e.a.owner<<" floor="<<e.a.high
          <<" old_bid="<<old.bid<<" new_bid="<<newer.bid<<" old_discard="<<old.discard<<" new_discard="<<newer.discard
          <<" dd="<<req<<" ms="<<ms<<"\n";
    }
    return r;
}
void print(const State& st,unsigned w,int arm,int baseline,const Result& r){
    for(int co=0;co<3;++co){
        const auto& a=r[co].old;const auto& b=r[co].newer;
        // Target-only upgrade is a derived counterfactual; no additional
        // rollout needed since the auction is frozen in all three regimes.
        const auto& own=a.owner==0?b:a;
        std::cout<<"A2_CASE id="<<st.id<<" world="<<w<<" co="<<co<<" action="<<arm<<" baseline="<<baseline
          <<" owner="<<a.owner<<" old_bid="<<a.bid<<" new_bid="<<b.bid
          <<" old_played="<<a.played<<" new_played="<<b.played<<" old_whist="<<a.whist<<" new_whist="<<b.whist
          <<" old_tricks="<<(a.owner>=0?a.tricks[a.owner]:-1)<<" new_tricks="<<(b.owner>=0?b.tricks[b.owner]:-1)
          <<" old3="<<a.score[0]<<" own3="<<own.score[0]<<" all3="<<b.score[0]<<"\n";
    }
}
}
int main(int argc,char** argv){
    using namespace a2;
    check(argc==2,"panel index");unsigned i=std::stoul(argv[1]);check(i<panel.size(),"panel index");
    auto st=reproduce(panel[i]);BidView v{st.own,replay(st.first,st.floor,st.history)};
    auto aa=arms(v);int cont=c::last_bid+1;for(int a:aa)if(a>=0&&a!=c::misere_bid)cont=std::min(cont,a);
    check(v.auction.allowed(cont),"no ordinary continuation");int baseline=bid(v);
    check(baseline==c::pass||baseline==cont,"panel baseline not represented");
    std::cout<<std::fixed<<std::setprecision(8)<<"A2_HAND id="<<st.id<<" group="<<(i<3?0:i<6?1:2)
      <<" own="<<st.own<<" first="<<st.first<<" floor="<<st.floor<<" baseline="<<baseline<<" cont="<<cont<<" prefix=";
    for(int b:st.history)std::cout<<b<<",";std::cout<<"\n";
    Audit audit;std::uint64_t rejected=0,checks=0;bool substituted=false;std::set<Mask> pickups;
    std::mt19937_64 outer(seed(st.id,0,0));
    for(unsigned w=0;w<samples;++w){
        TableDeal d;unsigned tries=0;
        do{check(++tries<=100000,"conditional sampling exhausted");d=draw(st.own,st.first,outer);}while(prefix(d,st.floor)!=st.history);
        rejected+=tries-1;pickups.insert(d.talon);
        auto x=BidView{d.hands[0],replay(st.first,st.floor,st.history)};
        check(x.own==v.own&&bid(x)==baseline&&arms(x)==aa,"concealed bid view changed");
        // Freeze both action arms before examining any terminal result.
        auto p=finish(d,v,c::pass),b=finish(d,v,cont);
        auto pass_result=simulate(d,p,st,w,audit,checks,substituted);
        auto cont_result=(p.a.owner==b.a.owner&&p.a.high==b.a.high)?pass_result:simulate(d,b,st,w,audit,checks,substituted);
        print(st,w,c::pass,baseline,pass_result);print(st,w,cont,baseline,cont_result);
        std::cout<<"A2_WORLD id="<<st.id<<" world="<<w<<" tries="<<tries<<" pickup="<<d.talon<<"\n";
    }
    check(audit.views==30*audit.played_games,"play census");
    std::cout<<"A2_AUDIT id="<<st.id<<" worlds="<<samples<<" rejected="<<rejected<<" distinct_pickups="<<pickups.size()
      <<" declaration_swaps="<<checks<<" played_games="<<audit.played_games<<" views="<<audit.views
      <<" swaps="<<audit.swaps<<" distinct="<<audit.distinct<<" raspas_views="<<audit.raspas_views<<"\n";
    std::cout<<"A2_PASS\n";
}
