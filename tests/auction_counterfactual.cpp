// Auction counterfactual pilot. No production bidder changes.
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
Play contract_play(const TableDeal& d,const c::Auction& a,unsigned budget,std::uint64_t seed,Audit& audit,bool swap){
    Play out;out.bid=a.high;
    // Freeze original actual post-auction policy for *both* branches.
    // No analytical or DD selector is selected by observing the real world.
    out.discard=c::discard_bot(d.hands[a.owner]|d.talon,a.high,seed);
    auto initial=c::contract(d,a.owner,a.high,out.discard),p=initial;
    if(!p.misere)for(int i=0;i<3;++i)if(i!=a.owner&&c::whist_bot(p.hand[i],a.high))out.whist|=1u<<i;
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
void print(unsigned id,unsigned w,unsigned budget,int arm,int baseline,const std::array<Outcome,3>& r){
    for(int co=0;co<3;++co){
        auto& a=r[co];
        std::cout<<"A_CASE id="<<id<<" world="<<w<<" budget="<<budget<<" co="<<co<<" action="<<arm<<" baseline="<<baseline
          <<" owner="<<a.owner<<" bid="<<a.bid<<" played="<<a.played<<" whist="<<a.whist<<" tricks0="<<a.tricks[0]<<" tricks1="<<a.tricks[1]<<" tricks2="<<a.tricks[2]
          <<" score3="<<a.score[0]<<" other1_3="<<a.score[1]<<" other2_3="<<a.score[2]<<"\n";
    }
}
int main(int argc,char** argv){
    check(argc==2,"shard argument");unsigned shard=std::stoul(argv[1]);check(shard<shards,"shard");
    std::mt19937_64 holdings(202612051401ULL);std::set<Mask> used;Audit audit;
    unsigned included=0,accepted=0,rejected=0,duplicate_draws=0,view_checks=0,selection_attempts=0;
    for(unsigned id=0;id<hands;++id){
        int first=id%3,floor=((id/3)%2)*5;unsigned streak=floor?2:0;
        bool borderline=id>=40;int target=(id%2)?-1:0;Mask own;
        // Exact adjacent integer margins of the existing strength rule,
        // not an estimated EV boundary. Deliberate enrichment is separate.
        for(unsigned tries=0;;++tries){
            check(tries<100000,"holding rejection exhausted");++selection_attempts;
            own=misere_selection::candidate(holdings);
            if(used.contains(own))continue;
            if(borderline&&(ordinary_margin(own,floor)!=target||misere_selection::rank_gaps(own,~own)<=11))continue;
            used.insert(own);break;
        }
        if(id%shards!=shard)continue;
        ++included;
        std::mt19937_64 history_rng(202612051402ULL+id),world_rng(202612051403ULL+id);
        // An independent simulated prefix determines the public information.
        // Sample evaluation worlds by rejection on exactly that prefix.
        // No actual future pickup appears in BidView.
        auto history=prefix(draw(own,first,history_rng),floor);
        BidView v{own,replay(first,floor,history)};int baseline=bid(v);auto choices=arms(v);
        check(choices.size()>=2,"no continuation");
        std::cout<<"A_HAND id="<<id<<" own="<<own<<" stratum="<<(borderline?1:0)<<" first="<<first<<" floor="<<floor<<" streak="<<streak
          <<" margin="<<ordinary_margin(own,floor)<<" high="<<v.auction.high<<" passed="<<v.auction.passed<<" baseline="<<baseline<<" prefix=";
        for(auto b:history)std::cout<<b<<",";std::cout<<" arms=";for(int b:choices)std::cout<<b<<",";std::cout<<"\n";
        std::set<Mask> distinct_pickups;
        for(unsigned w=0;w<worlds;++w){
            TableDeal d;unsigned tries=0;
            do{check(++tries<=100000,"conditional sampling exhausted");d=draw(own,first,world_rng);}while(prefix(d,floor)!=history);
            rejected+=tries-1;++accepted;duplicate_draws+=!distinct_pickups.insert(d.talon).second;
            auto projected=BidView{d.hands[0],replay(first,floor,history)};
            check(projected.own==v.own&&arms(projected)==choices&&bid(projected)==baseline,"concealed deal altered forced arms");++view_checks;
            std::cout<<"A_WORLD id="<<id<<" world="<<w<<" tries="<<tries<<" pickup="<<d.talon<<"\n";
            auto seed=202612051404ULL+id*worlds+w;
            // Each arm commits on the same public prefix before rollout.
            // Retain every arm, not the best realized alternative.
            std::map<std::tuple<int,int>,std::array<Outcome,3>> cache;
            for(int arm:choices){
                auto e=finish(d,v,arm);auto k=std::tuple{e.a.owner,e.a.high};
                auto it=cache.find(k);
                if(it==cache.end())it=cache.emplace(k,outcome(d,e,streak,4,seed,audit,w==0)).first;
                print(id,w,4,arm,baseline,it->second);
            }
            // Predeclared stronger tactical-policy check: first world of
            // every fifth holding. Descriptive paired sensitivity only.
            if(id%5==0&&w==0){
                cache.clear();
                for(int arm:choices){
                    auto e=finish(d,v,arm);auto k=std::tuple{e.a.owner,e.a.high};
                    auto it=cache.find(k);
                    if(it==cache.end())it=cache.emplace(k,outcome(d,e,streak,16,seed,audit,false)).first;
                    print(id,w,16,arm,baseline,it->second);
                }
            }
        }
        std::cout<<"A_SUPPORT id="<<id<<" accepted="<<worlds<<" distinct_pickups="<<distinct_pickups.size()<<"\n";
    }
    check(included==hands/shards&&accepted==included*worlds,"shard coverage");
    check(audit.views==audit.played_games*30,"play census");
    std::cout<<"A_AUDIT shard="<<shard<<" included="<<included<<" accepted="<<accepted<<" rejected="<<rejected
      <<" repeated_pickups="<<duplicate_draws<<" selection_attempts="<<selection_attempts<<" view_checks="<<view_checks
      <<" played_games="<<audit.played_games<<" views="<<audit.views<<" swaps="<<audit.swaps<<" distinct="<<audit.distinct<<" raspas_views="<<audit.raspas_views<<"\n";
    std::cout<<"AUCTION_PILOT_PASS\n";
}
