// P2/P3 research only. No replacement bidder is installed in Android.
// Counterfactuals are evaluated with common worlds and fixed downstream
// policies. Actual evaluation deals are never inputs to the candidate.
#include "competitive.hpp"
#include "pickup_advice.hpp"
#include "training.hpp"
#include <iostream>
#include <limits>
#include <numeric>
#include <tuple>
#include <string>
#include <chrono>
#include <map>
using namespace pref;
namespace c=competitive;
namespace {
void require(bool v,const char* why){if(!v)throw std::runtime_error(why);}
struct Request {
    Mask own;
    int first, floor;
    c::Convention convention;
    std::vector<int> history;
    unsigned streak=0;
};
c::Auction auction(const Request& r){
    c::Auction a(r.first,r.floor);for(int b:r.history)a.say(b);return a;
}
std::vector<int> actions(const c::Auction& a){
    std::vector<int> out;for(int b=-1;b<=c::last_bid;++b)if(a.allowed(b))out.push_back(b);return out;
}
// Exact uniform allocation of the 22 unknown cards, including ordered talon.
// Conditioning is explicitly on the legacy deterministic opponent model,
// not a claim about a human opponent's bidding distribution.
TableDeal draw(const Request& r,std::mt19937_64& rng){
    require(std::popcount(r.own)==10,"invalid actor hand");
    int actor=auction(r).turn;
    std::array<int,22> cards{};unsigned n=0;
    for(Mask m=~r.own;m;m&=m-1)cards[n++]=std::countr_zero(m);
    std::shuffle(cards.begin(),cards.end(),rng);
    TableDeal d;d.leader=r.first;d.hands[actor]=r.own;
    for(int i=0;i<20;++i)d.hands[(actor+1+i/10)%3]|=bit(cards[i]);
    for(Mask m=d.hands[0];m;m&=m-1)d.own_order.push_back(std::countr_zero(m));
    for(int i=20;i<22;++i){d.talon|=bit(cards[i]);d.own_order.push_back(cards[i]);}
    return d;
}
bool compatible(const Request& r,const TableDeal& d){
    c::Auction a(r.first,r.floor);
    for(int b:r.history){
        if(!a.allowed(b)||c::bid_bot(a,d.hands[a.turn])!=b)return false;
        a.say(b);
    }
    return true;
}
// Restricted single-deal linearized ledger: three times whist-equivalent
// net utility. Not full pulya closure, transfers, or exact tournament value.
std::array<int,3> utility(const c::Ledger& l){
    std::array<int,3> u{};int net=0;
    for(int i=0;i<3;++i)net+=l.pool[i]-l.mountain[i];
    for(int i=0;i<3;++i){
        u[i]=10*(3*(l.pool[i]-l.mountain[i])-net);
        for(int j=0;j<3;++j)u[i]+=3*(l.whists[i][j]-l.whists[j][i]);
    }
    require(u[0]+u[1]+u[2]==0,"ledger utility not zero sum");return u;
}
struct Outcome{int value,owner,bid;};
Outcome evaluate(const Request& r,const TableDeal& d,int action,std::uint64_t analysis){
    auto a=auction(r);int actor=a.turn;
    require(d.hands[actor]==r.own&&a.allowed(action),"counterfactual invalid");
    a.say(action);unsigned steps=0;
    while(!a.finished){a.say(c::bid_bot(a,d.hands[a.turn]));require(++steps<60,"auction loop");}
    if(a.owner<0){
        auto x=c::raspas(d,r.convention);
        while(x.played<30)c::play_raspas(x,c::raspas_bot(c::raspas_view(x)));
        return {utility(c::raspas_settlement(x,r.streak))[actor],-1,-1};
    }
    int dec=a.owner;Mask allowed=0;
    for(int b=0;b<=c::last_bid;++b)if(a.contract_allowed(b))allowed|=bit(b);
    auto pick=pickup::choose_contract({d.hands[dec]|d.talon,0,allowed,(d.leader-dec+3)%3,analysis},8);
    require(a.contract_allowed(pick.bid),"illegal rollout contract");
    auto initial=c::contract(d,dec,pick.bid,pick.discard);
    unsigned whist=0;
    if(pick.bid!=c::misere_bid){
        for(int i=0;i<3;++i)if(i!=dec&&c::whist_bot(initial.hand[i],pick.bid))whist|=1u<<i;
        if(!whist)return {utility(c::settlement(dec,pick.bid,0,{},false,r.convention))[actor],dec,pick.bid};
    }
    // A reduced two-world play budget is an explicit research approximation.
    // The rollout controller knows the sampled deal; the play policy sees
    // only the acting InformationSet. Closed defence is held fixed here.
    std::vector<int> path;std::mt19937_64 rng(analysis);
    while(path.size()<30){
        auto replay=table_replay(initial,d.talon,path);const auto& p=replay.p;
        auto m=legal(p);int card;
        auto key=rng();
        if(std::has_single_bit(m))card=std::countr_zero(m);
        else{
            auto info=table_information(replay,pick.discard,false);
            auto est=world_estimates(info,2,key,replay.tricks[dec],true);
            auto policy=p.misere&&p.next()==dec?DecisionPolicy::Zero:DecisionPolicy::Vote;
            card=select_move(info,est.estimates,policy,replay.tricks[dec]);
        }
        require(card>=0&&card<32&&(m&bit(card)),"rollout illegal move");
        path.push_back(card);
    }
    auto replay=table_replay(initial,d.talon,path);
    return {utility(c::settlement(dec,pick.bid,whist,replay.tricks,true,r.convention))[actor],dec,pick.bid};
}
struct Choice{
    int bid;unsigned accepted,attempts;
    std::vector<long long> totals,delta_squares;
    long long elapsed_us=0;
};
int select_bid(const std::vector<int>& bids,int baseline,const Choice& c,unsigned requested){
    require(bids.size()==c.totals.size(),"action count");
    auto i=std::find(bids.begin(),bids.end(),baseline)-bids.begin();
    require(i<bids.size(),"baseline not legal");
    if(c.accepted!=requested)return baseline;
    for(unsigned j=0;j<bids.size();++j)if(c.totals[j]>c.totals[i])i=j;
    return bids[i];
}
// Nested prefixes isolate sampling depth: never redraw the earlier worlds
// at the next checkpoint. Separate streams expose Monte Carlo instability.
std::vector<Choice> choose_prefixes(const Request& r,const std::vector<unsigned>& budgets,std::uint64_t seed){
    require(!budgets.empty()&&budgets.front()>0&&std::is_sorted(budgets.begin(),budgets.end()),"invalid budgets");
    auto a=auction(r);auto bids=actions(a);
    int baseline=c::bid_bot(a,r.own);
    auto bi=std::find(bids.begin(),bids.end(),baseline)-bids.begin();
    require(bi<bids.size(),"baseline not legal");
    Choice out{baseline,0,0,std::vector<long long>(bids.size()),std::vector<long long>(bids.size())};
    std::vector<Choice> results;
    std::mt19937_64 allocation(seed),analysis(seed^0xb6f835cfda7628e1ULL);
    auto begin=std::chrono::steady_clock::now();
    for(unsigned worlds:budgets){
        while(out.accepted<worlds&&out.attempts<256){
            ++out.attempts;auto d=draw(r,allocation);
            if(!compatible(r,d))continue;
            auto key=analysis();++out.accepted;
            std::vector<int> values;
            for(int bid:bids)values.push_back(evaluate(r,d,bid,key).value);
            for(unsigned j=0;j<bids.size();++j){
                out.totals[j]+=values[j];
                long long delta=static_cast<long long>(values[j])-values[bi];
                out.delta_squares[j]+=delta*delta;
            }
        }
        // Do not select based on an incomplete requested prefix.
        out.bid=select_bid(bids,baseline,out,worlds);
        out.elapsed_us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-begin).count();
        results.push_back(out);
    }
    return results;
}
void self_test(){
    const std::vector<int> bids{-1,0,15};
    Choice synthetic{-1,4,4,{20,20,19},{0,0,0}};
    require(select_bid(bids,-1,synthetic,4)==-1,"baseline tie");
    synthetic.totals[1]=21;
    require(select_bid(bids,-1,synthetic,4)==0,"positive paired mean");
    require(select_bid(bids,-1,synthetic,8)==-1,"incomplete prefix must retain baseline");
    auto d=table_deal(42,1);
    Request r{d.hands[1],1,0,c::Convention::Sochi,{}};
    std::mt19937_64 a(73),b(73);
    for(int i=0;i<32;++i){
        auto x=draw(r,a),y=draw(r,b);
        require(x.hands==y.hands&&x.talon==y.talon&&x.own_order==y.own_order,"draw reproducibility");
        require(x.hands[1]==r.own&&std::popcount(x.talon)==2,"actor/talon capacity");
        Mask seen=x.talon;
        for(Mask h:x.hands){require(std::popcount(h)==10&&!(seen&h),"partition");seen|=h;}
        require(seen==~Mask{0}&&x.own_order.size()==12,"deck completeness");
        require(compatible(r,x),"empty history must accept");
    }
    c::Ledger l;l.pool[0]=2;l.whists[1][0]=4;
    require(utility(l)==std::array<int,3>{28,-8,-20},"linearized utility reference");
    auto p=actions(auction(r));require(std::find(p.begin(),p.end(),-1)!=p.end(),"pass omitted");
    // All-pass and contract outcomes are reachable from the same world.
    auto all=c::Auction(1);all.say(-1);all.say(-1);
    Request last{d.hands[all.turn],1,0,c::Convention::Sochi,{-1,-1}};
    auto pass=evaluate(last,d,-1,42);
    require(pass.owner==-1&&pass.bid==-1,"passout outcome");
    auto bid=evaluate(last,d,0,42);
    require(bid.owner==all.turn&&bid.bid>=0&&bid.bid!=c::misere_bid,"forced auction winner");
    auto prefix=choose_prefixes(r,{1,2},1234),single=choose_prefixes(r,{1},1234);
    require(prefix[0].totals==single[0].totals&&prefix[0].delta_squares==single[0].delta_squares
        &&prefix[0].bid==single[0].bid&&prefix[0].attempts==single[0].attempts,"nested prefix changed");
    require(prefix[1].accepted==2&&prefix[1].attempts==2,"unconditioned sample count");
}
struct Summary{unsigned n=0,covered=0,changed=0,up=0,down=0;long long sum=0;int worst=0,best=0;};
}
int main(int argc,char** argv){
    if(argc==2&&std::string(argv[1])=="--self-test"){self_test();return 0;}
    unsigned target=argc>1?std::stoul(argv[1]):4,worlds=argc>2?std::stoul(argv[2]):4;
    std::uint64_t seed=argc>3?std::stoull(argv[3]):2026120716ULL;
    require(target>=1&&target<=64&&worlds>=1&&worlds<=32,"study budget");
    std::mt19937_64 deals(seed),policy_seeds(seed^0x9fe5a12d84c370b1ULL),evaluation_seeds(seed^0x304ba1c8b3e50c27ULL);
    std::vector<unsigned> budgets;
    for(unsigned n=4;n<worlds;n*=2)budgets.push_back(n);
    budgets.push_back(worlds);
    constexpr unsigned streams=2;
    std::cout<<"CONTEXT,convention,phase,deal_seed,actor,floor,history_length,stream,budget,baseline,candidate,accepted,attempts,baseline_value,candidate_value,delta,baseline_owner,candidate_owner,baseline_contract,candidate_contract,cumulative_us\n";
    std::cout<<"ACTION_HEADER,convention,phase,deal_seed,stream,budget,bid,accepted,total,paired_delta_sum,paired_delta_squares\n";
    for(auto convention:{c::Convention::Sochi,c::Convention::Rostov,c::Convention::Leningrad}){
        std::array<Summary,2> sums{};
        std::vector<std::array<Summary,2>> by_budget(streams*budgets.size());
        for(unsigned attempt=0;attempt<4096&&(sums[0].n<target||sums[1].n<target);++attempt){
            auto ds=deals();auto d=table_deal(ds,attempt%3);
            unsigned streak=convention==c::Convention::Leningrad?attempt%3:0;
            int floor=5*streak;c::Auction a(d.leader,floor);std::vector<int> history;
            while(!a.finished){
                int actor=a.turn,base=c::bid_bot(a,d.hands[actor]);
                int phase=bool(a.spoken&(1u<<actor));auto& s=sums[phase];
                // At most one observation per phase per deal; select by
                // reachable public context, never by eventual outcome.
                if(s.n<target&&actions(a).size()>1){
                    bool already=false;
                    c::Auction earlier(d.leader,floor);
                    for(int b:history){
                        if(bool(earlier.spoken&(1u<<earlier.turn))==bool(phase)&&actions(earlier).size()>1)already=true;
                        earlier.say(b);
                    }
                    if(!already){
                        Request r{d.hands[actor],d.leader,floor,convention,history,streak};
                        auto policy_seed=policy_seeds(),eval=evaluation_seeds();
                        auto old=evaluate(r,d,base,eval);
                        std::map<int,Outcome> evaluated{{base,old}};
                        auto candidates=actions(a);
                        auto base_index=std::find(candidates.begin(),candidates.end(),base)-candidates.begin();
                        ++s.n;
                        for(unsigned stream=0;stream<streams;++stream){
                            auto choices=choose_prefixes(r,budgets,policy_seed^(stream?0x722e18a5dd457c91ULL:0ULL));
                            for(unsigned k=0;k<budgets.size();++k){
                                const auto& choice=choices[k];unsigned budget=budgets[k];
                                if(!evaluated.count(choice.bid))evaluated.emplace(choice.bid,evaluate(r,d,choice.bid,eval));
                                auto now=evaluated.at(choice.bid);
                                int delta=now.value-old.value;
                                auto& summary=by_budget[stream*budgets.size()+k][phase];
                                ++summary.n;summary.covered+=choice.accepted==budget;summary.changed+=choice.bid!=base;
                                summary.up+=delta>0;summary.down+=delta<0;summary.sum+=delta;
                                summary.worst=std::min(summary.worst,delta);summary.best=std::max(summary.best,delta);
                                std::cout<<"CONTEXT,"<<int(convention)<<','<<phase<<','<<ds<<','<<actor<<','<<floor<<','<<history.size()<<','<<stream<<','<<budget<<','<<base<<','<<choice.bid<<','<<choice.accepted<<','<<choice.attempts<<','<<old.value<<','<<now.value<<','<<delta<<','<<old.owner<<','<<now.owner<<','<<old.bid<<','<<now.bid<<','<<choice.elapsed_us<<'\n';
                                for(unsigned j=0;j<candidates.size();++j)std::cout<<"ACTION,"<<int(convention)<<','<<phase<<','<<ds<<','<<stream<<','<<budget<<','<<candidates[j]<<','<<choice.accepted<<','<<choice.totals[j]<<','<<choice.totals[j]-choice.totals[base_index]<<','<<choice.delta_squares[j]<<'\n';
                            }
                        }
                    }
                }
                history.push_back(base);a.say(base);require(history.size()<60,"baseline loop");
            }
        }
        for(unsigned stream=0;stream<streams;++stream)for(unsigned k=0;k<budgets.size();++k)for(int phase=0;phase<2;++phase){
            auto s=by_budget[stream*budgets.size()+k][phase];require(s.n==target,"insufficient eligible contexts");
            std::cout<<"SUMMARY,"<<int(convention)<<','<<phase<<",stream,"<<stream<<",budget,"<<budgets[k]<<",n,"<<s.n<<",covered,"<<s.covered<<",changed,"<<s.changed<<",up,"<<s.up<<",down,"<<s.down<<",sum_3x_whists,"<<s.sum<<",worst,"<<s.worst<<",best,"<<s.best<<'\n';
        }
    }
}
