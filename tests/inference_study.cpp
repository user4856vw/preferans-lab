// Paired decision benchmark: fixed public histories, no production policy changes.
#include "table_game.hpp"
#include "training.hpp"
#include "packed_endgame.hpp"
#include <chrono>
#include <ctime>
#include <iostream>
#include <iomanip>
#include <set>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
struct Measure{double wall=0,cpu=0;SolverMetrics m{};WorldEstimate w;};
Measure measure(const InformationSet& x,unsigned budget,std::uint64_t seed,int taken,bool hybrid){
    reset_solver_metrics(true); // identical cold-cache boundary; not timed
    auto cpu=std::clock();auto start=Clock::now();
    Measure r;
    if(hybrid)r.w=world_estimates(x,budget,seed,taken,true);
    else r.w={training_estimates(x,budget,seed,taken),budget,false};
    r.wall=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    r.cpu=1000.0*(std::clock()-cpu)/CLOCKS_PER_SEC;r.m=solver_metrics();return r;
}
int main(int argc,char** argv){try{
    if(argc!=5)throw std::invalid_argument("usage: inference-study DEALS BUDGET SEED random|engine");
    unsigned n=std::stoul(argv[1]),budget=std::stoul(argv[2]);std::uint64_t seed=std::stoull(argv[3]);
    std::string policy=argv[4];check(n>0&&(budget==0||budget==8||budget==32||budget==128)&&(policy=="random"||policy=="engine"),"invalid parameters");
    load_endgames_from_environment();std::mt19937_64 master(seed);
    std::cout<<std::setprecision(12);
    std::cout<<"deal,contract,policy,trick,actor,forced,raw,follow,full,budget,fixed_worlds,hybrid_worlds,exact,fixed_ms,hybrid_ms,fixed_cpu_ms,hybrid_cpu_ms,fixed_solves,hybrid_solves,fixed_hits,hybrid_hits,fixed_card,hybrid_card\n";
    for(unsigned d=0;d<n;++d){
        auto deal_seed=master();auto analysis_seed=master();std::mt19937_64 rng(analysis_seed);
        int mode=d%6,leader=(d/6)%3,dec=(leader+(d/6+d%6+d/18)%3)%3;
        auto deal=table_deal(deal_seed,leader);Position initial;
        initial.hand=deal.hands;initial.leader=leader;initial.declarer=dec;initial.trump=std::min(mode,no_trump);initial.misere=mode==5;
        initial.hand[dec]|=deal.talon;Mask dead=0;
        for(int i=0;i<2;++i){Mask h=initial.hand[dec];unsigned k=std::uniform_int_distribution<unsigned>(0,std::popcount(h)-1)(rng);while(k--)h&=h-1;Mask b=bit(std::countr_zero(h));dead|=b;initial.hand[dec]&=~b;}
        validate(initial);Position p=initial;std::vector<int> history;std::array<Mask,seats> follow{},raw{};
        for(int i=0;i<seats;++i)if(i!=dec)follow[i]=raw[i]=deal.talon;
        int taken=0;
        for(unsigned step=0;step<30;++step){
            int who=p.next();auto key=rng();Mask m=legal(p);check(m!=0,"unexpected terminal state");
            bool forced=std::has_single_bit(m);int c=std::countr_zero(m);
            if(!forced){
                auto replay=table_replay(initial,deal.talon,history);
                // Closed defence in every mode; talon public, discard private to declarer.
                auto x=table_information(replay,dead,false);
                auto f=x;f.forbidden=follow;auto z=x;z.forbidden=raw;
                PreparedSampler actual(x),led(f),unconstrained(z);
                auto full=actual.world_count(),follow_n=led.world_count(),raw_n=unconstrained.world_count();
                // Both ablations still enforce the visible CURRENT partial trick
                // inside PreparedSampler. Only completed historical deductions differ.
                check(full>0&&full<=follow_n&&follow_n<=raw_n,"support order");
                check(!(p.hand[0]&x.forbidden[0])&&!(p.hand[1]&x.forbidden[1])&&!(p.hand[2]&x.forbidden[2]),"actual world excluded");
                if(mode>=4)check(full==follow_n,"no-trump control differs");
                auto decision_policy=p.misere&&who==dec?DecisionPolicy::Zero:DecisionPolicy::Vote;
                Measure fixed,hybrid;int fc=-1,hc=-1;
                if(budget){
                    if((d+step)%2){fixed=measure(x,budget,key,taken,false);hybrid=measure(x,budget,key,taken,true);}
                    else{hybrid=measure(x,budget,key,taken,true);fixed=measure(x,budget,key,taken,false);}
                    fc=select_move(x,fixed.w.estimates,decision_policy,taken);hc=select_move(x,hybrid.w.estimates,decision_policy,taken);
                    check((m&bit(fc))&&(m&bit(hc)),"illegal recommendation");
                    check(hybrid.w.worlds==(full<=budget?full:budget),"hybrid denominator");
                    if(full>budget){check(fc==hc&&fixed.w.estimates.size()==hybrid.w.estimates.size(),"fallback mismatch");
                        for(unsigned i=0;i<fixed.w.estimates.size();++i){auto a=fixed.w.estimates[i],b=hybrid.w.estimates[i];check(a.card==b.card&&a.mean==b.mean&&a.votes==b.votes&&a.histogram==b.histogram,"fallback estimator mismatch");}}
                    if(full<=budget){check(hybrid.w.exact,"eligible support not enumerated");for(auto a:hybrid.w.estimates){unsigned sum=0;for(auto v:a.histogram)sum+=v;check(sum==full,"wrong exact histogram denominator");}}
                }
                std::cout<<d<<','<<mode<<','<<policy<<','<<step/3+1<<','<<who<<",0,"<<raw_n<<','<<follow_n<<','<<full<<','<<budget<<','<<fixed.w.worlds<<','<<hybrid.w.worlds<<','<<hybrid.w.exact<<','<<fixed.wall<<','<<hybrid.wall<<','<<fixed.cpu<<','<<hybrid.cpu<<','<<fixed.m.solves<<','<<hybrid.m.solves<<','<<fixed.m.hits<<','<<hybrid.m.hits<<','<<fc<<','<<hc<<'\n';
                // Generate ONE shared history, independent of the variants.
                // Separate fixed 8-sample reference policy for engine-driven games.
                if(policy=="engine")c=training_bot(x,8,key,taken,decision_policy);
                else{unsigned k=std::uniform_int_distribution<unsigned>(0,std::popcount(m)-1)(rng);while(k--)m&=m-1;c=std::countr_zero(m);}
            }else std::cout<<d<<','<<mode<<','<<policy<<','<<step/3+1<<','<<who<<",1,0,0,0,"<<budget<<",0,0,0,0,0,0,0,0,0,0,0,"<<c<<','<<c<<'\n';
            if(!p.table.empty()&&c/ranks!=p.table[0]/ranks)follow[who]|=Mask{255}<<((p.table[0]/ranks)*ranks);
            history.push_back(c);auto [q,g]=play(p,c);p=std::move(q);taken+=g;
        }
        check(!legal(p),"game not complete");
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
