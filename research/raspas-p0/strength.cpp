// Independent seeded evaluation of the actual public-only P0 candidate.
// No suit heuristic and no financial optimization.
#include "raspas_public.hpp"
#include <iostream>
#include <chrono>
#include <ctime>
using namespace pref;
namespace rr=raspas_public;namespace c=competitive;
int main(int argc,char** argv){
    try{
        if(argc!=4)throw std::invalid_argument("convention cohort deals");
        int cv=std::stoi(argv[1]),cohort=std::stoi(argv[2]),n=std::stoi(argv[3]);
        if(cv<0||cv>2||cohort<0||cohort>1||n<1)throw std::invalid_argument("arguments");
        // Disjoint random streams, independent from previous experiment.
        std::mt19937_64 deal_rng(0x671037acd8823ULL+cv*101+cohort*313);
        std::mt19937_64 analysis_rng(0xf98302b8dd8aULL+cv*907+cohort*37);
        auto convention=static_cast<c::Convention>(cv);
        std::cout<<"convention,cohort,deal,hero,opponent,budget,own_tricks,wall_us,cpu_us\n";
        int accepted=0,generated=0;
        while(accepted<n){
            if(++generated>n*10000)throw std::runtime_error("auction filter exhaustion");
            auto d=table_deal(deal_rng(),accepted%3);
            int hero=(accepted/3)%3;
            if(cohort){
                c::Auction auction(d.leader,c::leningrad(convention)?5*((accepted/9)%3):0);
                bool pass=true;
                while(!auction.finished){if(c::bid_bot(auction,d.hands[auction.turn])!=c::pass){pass=false;break;}auction.say(c::pass);}
                if(!pass)continue;
            }
            // One analysis stream per deal from a different RNG. Same seeds for
            // matched variants; seed never depends on deal-generation RNG.
            auto analysis=analysis_rng();
            for(int opponent=0;opponent<2;opponent++)for(unsigned budget:{0,8,32,128}){
                std::vector<int> history;rr::View view;auto r=rr::replay(d,convention,history,view);
                auto start=std::chrono::steady_clock::now();auto cpu=std::clock();
                while(r.played<30){
                    unsigned use=r.p.next()==hero?budget:opponent?32:0;
                    int card=use?rr::choose(view,use,rr::decision_seed(analysis,r.played),1).card:c::raspas_bot(r);
                    history.push_back(card);r=rr::replay(d,convention,history,view);
                }
                if(r.tricks[0]+r.tricks[1]+r.tricks[2]!=10)throw std::runtime_error("trick conservation");
                auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
                auto cpu_us=1000000.0*(std::clock()-cpu)/CLOCKS_PER_SEC;
                std::cout<<cv<<','<<cohort<<','<<accepted<<','<<hero<<','<<opponent<<','<<budget<<','<<r.tricks[hero]<<','<<elapsed<<','<<cpu_us<<'\n';
            }
            ++accepted;
        }
        std::cerr<<"accepted="<<accepted<<" generated="<<generated<<"\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
