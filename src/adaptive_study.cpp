#include "training.hpp"
#include "table_game.hpp"
#include "misere_selection.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <string>
using namespace pref;
struct Result {int tricks=0;unsigned draws=0,decisions=0,early=0;double ms=0;};
Result play_deal(const misere_selection::SelectedDeal& d,std::uint64_t seed,bool adaptive,unsigned budget,bool open){
    auto start=std::chrono::steady_clock::now();Result r;std::vector<int> path;std::mt19937_64 rng(seed);
    auto p=d.position;
    while(legal(p)){
        auto history=table_replay(d.position,d.talon,path);
        auto key=rng();auto mask=legal(p);int c;
        if(std::has_single_bit(mask))c=std::countr_zero(mask);
        else{
            auto x=table_information(history,d.discard,misere_exposed(open,d.position.leader,p.declarer,path.size()));
            if(p.next()==p.declarer){
                ++r.decisions;auto begin=std::chrono::steady_clock::now();
                if(adaptive){auto z=adaptive_estimates(x,8,budget,.05,key,r.tricks,DecisionPolicy::Zero);c=z.card;r.draws+=z.samples;r.early+=z.samples<budget;}
                else{c=training_bot(x,budget,key,r.tricks,DecisionPolicy::Zero);r.draws+=budget;}
                r.ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
            }else c=training_bot(x,32,key,r.tricks,DecisionPolicy::Vote);
        }
        path.push_back(c);auto [q,g]=play(p,c);p=q;r.tricks+=g;
    }return r;
}
int main(int argc,char** argv){
    unsigned n=argc>1?std::stoul(argv[1]):18,pool=argc>2?std::stoul(argv[2]):16;bool open=argc>3&&std::string(argv[3])=="open";
    unsigned budget=128;std::mt19937_64 rng(2026120103+pool);
    std::cout<<"deal,pool,open,fixed_tricks,adaptive_tricks,fixed_draws,adaptive_draws,fixed_ms,adaptive_ms,adaptive_decisions,early\n";
    for(unsigned i=0;i<n;++i){
        auto d=misere_selection::selected_deal(pool,i%3,(i/3)%3,rng);auto seed=rng();Result a,b;
        // Alternate timing order; cold external cache per treatment.
        if(i%2==0){reset_solver_metrics(true);a=play_deal(d,seed,false,budget,open);reset_solver_metrics(true);b=play_deal(d,seed,true,budget,open);}
        else{reset_solver_metrics(true);b=play_deal(d,seed,true,budget,open);reset_solver_metrics(true);a=play_deal(d,seed,false,budget,open);}
        std::cout<<i<<','<<pool<<','<<open<<','<<a.tricks<<','<<b.tricks<<','<<a.draws<<','<<b.draws<<','<<a.ms<<','<<b.ms<<','<<b.decisions<<','<<b.early<<'\n';
    }
}
