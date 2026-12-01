#include "misere_inference.hpp"
#include "table_game.hpp"
#include "process_workers.hpp"
#include "packed_endgame.hpp"
#include <iostream>
#include <iomanip>
#include <fstream>
#include <chrono>
#include <string>
using namespace pref;
enum Variant {Vote,Zero,Sochi,Leningrad,Exact,Bid,Play,Variants};
constexpr const char* names[]={"vote","zero","sochi","leningrad","exact","bid","play"};
struct Result {int tricks=0;unsigned decisions=0,enumerated=0,fallback=0;double ess=0,ms=0;};
struct Task {std::array<Mask,3> hands{};Mask prebid=0,talon=0,discard=0;std::array<std::uint64_t,3> seeds{};};
Result game(const Task& t,int leader,int declarer,int tested,Variant variant,unsigned budget,unsigned opponent_budget,DecisionPolicy opponent,bool open,unsigned pool){
    Position p;p.hand=t.hands;p.leader=leader;p.declarer=declarer;p.misere=true;
    const auto initial=p;std::vector<int> path;std::vector<PublicPlay> history;Result result;std::mt19937_64 rng(t.seeds[tested]);
    while(legal(p)){
        int who=p.next();auto s=rng();auto m=legal(p);int c;
        if(std::has_single_bit(m))c=std::countr_zero(m);
        else{
            auto r=table_replay(initial,t.talon,path);
            auto x=table_information(r,t.discard,misere_exposed(open,leader,declarer,path.size()));
            if(who!=tested)c=training_bot(x,opponent_budget,s,result.tricks,opponent);
            else{
                ++result.decisions;auto begin=std::chrono::steady_clock::now();
                if(variant==Bid||variant==Play){
                    auto z=inferred_sochi(x,budget,s,result.tricks,leader,t.talon,history,pool,variant==Play);
                    c=z.card;result.fallback+=z.fallback;result.ess+=z.ess;
                }else{
                    auto policy=variant==Vote?DecisionPolicy::Vote:variant==Zero?DecisionPolicy::Zero:variant==Leningrad?DecisionPolicy::ScoreLeningrad:DecisionPolicy::ScoreSochi;
                    auto a=world_estimates(x,budget,s,result.tricks,variant==Exact);
                    c=select_move(x,a.estimates,policy,result.tricks);result.enumerated+=a.exact;
                }
                result.ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
            }
        }
        history.push_back({who,c});path.push_back(c);auto [q,g]=play(p,c);p=q;result.tricks+=g;
    }
    return result;
}
int main(int argc,char** argv){try{
    if(argc!=9)throw std::invalid_argument("usage: policy-study DEALS POOL open|closed vote|zero BUDGET OPP_BUDGET SEED WORKERS");
    unsigned n=std::stoul(argv[1]),pool=std::stoul(argv[2]),budget=std::stoul(argv[5]),opp=std::stoul(argv[6]);
    std::string exposure=argv[3],op=argv[4];bool open=exposure=="open";
    if(!n||!pool||pool>64||!budget||!opp||(exposure!="open"&&exposure!="closed")||(op!="vote"&&op!="zero"))throw std::invalid_argument("invalid study parameters");
    auto seed=std::stoull(argv[7]);auto workers=parse_workers(argv[8]);load_endgames_from_environment();
    auto opponent=op=="vote"?DecisionPolicy::Vote:DecisionPolicy::Zero;
    std::mt19937_64 rng(seed);std::vector<Task> tasks(n);
    for(unsigned i=0;i<n;++i){auto d=misere_selection::selected_deal(pool,i%3,(i/3)%3,rng);tasks[i]={d.position.hand,d.prebid,d.talon,d.discard,{rng(),rng(),rng()}};}
    using Row=std::array<std::array<Result,Variants>,3>;
    auto results=process_deals<Row>(n,workers,[&](unsigned i){Row out{};
        for(int seat=0;seat<3;++seat)for(int v=0;v<Variants;++v)out[seat][v]=game(tasks[i],i%3,(i/3)%3,seat,Variant(v),budget,opp,opponent,open,pool);return out;});
    std::cout<<"deal,pool,exposure,opponent,budget,opp_budget,seed,leader,declarer,prebid,hand0,hand1,hand2,talon,discard,gap,seat,policy,tricks,decisions,enumerated,fallback,ess_sum,ms\n";
    for(unsigned i=0;i<n;++i)for(int seat=0;seat<3;++seat)for(int v=0;v<Variants;++v){auto& t=tasks[i];auto& r=results[i][seat][v];
        std::cout<<i<<','<<pool<<','<<exposure<<','<<op<<','<<budget<<','<<opp<<','<<seed<<','<<i%3<<','<<(i/3)%3<<','<<t.prebid<<','<<t.hands[0]<<','<<t.hands[1]<<','<<t.hands[2]<<','<<t.talon<<','<<t.discard<<','<<misere_selection::rank_gaps(t.prebid,~t.prebid)<<','<<seat<<','<<names[v]<<','<<r.tricks<<','<<r.decisions<<','<<r.enumerated<<','<<r.fallback<<','<<r.ess<<','<<r.ms<<'\n';}
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
