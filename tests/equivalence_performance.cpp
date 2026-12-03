#include "training.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace pref;
using Clock=std::chrono::steady_clock;
void emit(const std::vector<TrainingEstimate>& estimates){
    std::cout<<"[";
    bool first=true;
    for(const auto& e:estimates){
        if(!first)std::cout<<",";first=false;
        std::cout<<"["<<e.card<<","<<e.mean<<","<<e.votes<<","<<e.zero<<",[";
        for(unsigned i=0;i<e.histogram.size();++i){if(i)std::cout<<",";std::cout<<e.histogram[i];}
        std::cout<<"]]";
    }
    std::cout<<"]";
}
int main(){
    load_endgames_from_environment();
    // Exclude one-time vendor initialization. Each timed request starts with
    // an empty root cache and an explicitly reset vendor search generation.
    Position warm;warm.hand={bit(0),bit(1),bit(2)};
    optimized_uncached(warm);
    std::cout<<std::setprecision(17);
    std::uint64_t deal,seed;int mode,leader,decl,ply;unsigned budget;char kind;
    while(std::cin>>deal>>mode>>leader>>decl>>ply>>budget>>seed>>kind){
        try{
            auto initial=training_deal(deal,10,std::min(mode,no_trump),mode==5);
            initial.leader=leader;initial.declarer=decl;
            auto p=initial;std::vector<int> path;int taken=0;
            // Independent, policy-free prefix; deterministic across revisions.
            std::mt19937_64 g(deal^0x9e3779b97f4a7c15ULL);
            for(int i=0;i<ply;++i){
                Mask m=legal(p);unsigned k=g()%std::popcount(m);
                while(k--)m&=m-1;
                int c=std::countr_zero(m);path.push_back(c);
                auto [q,t]=play(p,c);p=std::move(q);taken+=t;
            }
            auto x=training_information(initial,path,p.next());
            auto policy=x.misere&&x.observer==x.declarer?DecisionPolicy::Zero:DecisionPolicy::Vote;
            PreparedSampler support(x);
            warm.trump=p.trump;warm.misere=p.misere;warm.declarer=p.declarer;
            optimized_uncached(warm);reset_solver_metrics(true);
            auto t=Clock::now();auto cpu=std::clock();
            std::vector<TrainingEstimate> a;unsigned n=0;bool exact=false,certified=false;int card=-1;
            if(kind=='F'){
                auto z=world_estimates(x,budget,seed,taken,true);
                n=z.worlds;exact=z.exact;a=std::move(z.estimates);card=select_move(x,a,policy,taken);
            }else if(kind=='A'){
                auto z=adaptive_estimates(x,8,budget,.05,seed,taken,policy);
                n=z.samples;certified=z.certified;card=z.card;a=std::move(z.estimates);
            }else if(kind=='S'){
                a=training_estimates(x,budget,seed,taken);n=budget;card=select_move(x,a,policy,taken);
            }else throw std::invalid_argument("kind");
            double cpu_ms=1000.0*(std::clock()-cpu)/CLOCKS_PER_SEC;
            double wall=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
            auto m=solver_metrics();
            // Report the observable state and history to verify input parity.
            std::cout<<"{\"wall_ms\":"<<wall<<",\"cpu_ms\":"<<cpu_ms<<",\"solves\":"<<m.solves<<",\"hits\":"<<m.hits
                <<",\"samples\":"<<n<<",\"exact\":"<<(exact?"true":"false")<<",\"certified\":"<<(certified?"true":"false")
                <<",\"selected\":"<<card<<",\"support\":"<<support.world_count()<<",\"own\":"<<x.own<<",\"unseen\":"<<x.unseen
                <<",\"actor\":"<<x.observer<<",\"taken\":"<<taken<<",\"path\":[";
            for(unsigned i=0;i<path.size();++i){if(i)std::cout<<",";std::cout<<path[i];}
            std::cout<<"],\"estimates\":";emit(a);std::cout<<"}"<<std::endl;
        }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
    }
}
