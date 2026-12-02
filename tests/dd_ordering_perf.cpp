#include "engine.hpp"
#include "Preferans.h"
#include "training.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
struct Case{Position p;int cohort,mode,depth,partial,batch,world;};
int main(int argc,char** argv){try{
    if(argc!=10)throw std::invalid_argument("usage: dd-ordering-perf ENDGAME_DIR tune|holdout|quick all|trump|nt|misere six ordering indices");
    std::string dir=argv[1],size=argv[2],group=argv[3];
    check(size=="tune"||size=="holdout"||size=="quick","invalid size");
    check(group=="all"||group=="trump"||group=="nt"||group=="misere","invalid group");
    bool quick=size=="quick",tune=size=="tune",on=true;
    int cfg[6];const int bounds[]={10,360,10,60,10,60};
    for(int i=0;i<6;++i){cfg[i]=std::stoi(argv[i+4]);check(cfg[i]>=0&&cfg[i]<bounds[i],"invalid ordering index");}
    PREFERANS_ORDER_FIRST_MOVE=cfg[0];PREFERANS_ORDER_OTHER_MOVES=cfg[1];
    PREFERANS_ORDER_FIRST_MOVE_NT=cfg[2];PREFERANS_ORDER_OTHER_MOVES_NT=cfg[3];
    PREFERANS_ORDER_FIRST_MOVE_MISERE=cfg[4];PREFERANS_ORDER_OTHER_MOVES_MISERE=cfg[5];
    std::mt19937_64 deals(tune?0x33bf2e01d9077b4aULL:0x74c81d2bdba7291fULL),analysis(tune?0x4abde69c205a0713ULL:0x6a2c561dca7794e8ULL);
    std::vector<Case> cases;
    auto initial=[&](int depth,int mode,int trial){
        auto p=training_deal(deals(),depth,std::min(mode,no_trump),mode==5);
        p.leader=trial%3;p.declarer=(trial/3)%3;return p;
    };
    auto partial_path=[&](Position p,int n){
        std::vector<int> path;
        for(int i=0;i<n;++i){
            Mask m=legal(p);unsigned j=std::uniform_int_distribution<unsigned>(0,std::popcount(m)-1)(analysis);
            while(j--)m&=m-1;
            int c=std::countr_zero(m);path.push_back(c);p=play(p,c).first;
        }
        return path;
    };
    // Independent random full-information roots. All four trump identities,
    // NT and misere; include both tablebase depths explicitly.
    for(int mode=0;mode<6;++mode)for(int depth=3;depth<=10;++depth)
        for(int trial=0;trial<(quick?3:tune?24:192);++trial){
            auto p=initial(depth,mode,trial);int n=trial%3;
            auto path=partial_path(p,n);
            cases.push_back({replay(p,path).position,0,mode,depth,n,trial,0});
        }
    // A second independent cohort approximates the kibitzer's workload:
    // 32 worlds from the same legitimate information set, with unchanged
    // prepared sampling and RNG. No actual hidden opponent cards supplied.
    // Worlds from one information set are clustered, not independent trials.
    for(int mode=0;mode<6;++mode)for(int depth:{4,6,8,10})
        for(int batch=0;batch<(quick?1:tune?2:16);++batch){
            auto p=initial(depth,mode,batch);int n=batch%3;auto path=partial_path(p,n);
            auto actual=replay(p,path).position;
            auto info=training_information(p,path,actual.next());
            PreparedSampler sampler(info);
            for(int w=0;w<(quick?4:tune?16:32);++w)
                cases.push_back({sampler.draw(analysis),1,mode,depth,n,batch,w});
        }
    cases.erase(std::remove_if(cases.begin(),cases.end(),[&](const Case& c){
        return group!="all"&&!(group=="trump"&&c.mode<4)&&!(group=="nt"&&c.mode==4)&&!(group=="misere"&&c.mode==5);
    }),cases.end());
    // Tablebase generation and file verification excluded from timed region;
    // identical byte-for-byte assets shared by all four solver builds.
    std::shared_ptr<PackedEndgame> three,four;
    if(on){
        auto load=[&](int depth){
            std::ifstream f(dir+"/endgame"+std::to_string(depth)+".bin",std::ios::binary);
            check(bool(f),"required tablebase absent");
            auto t=std::make_shared<PackedEndgame>(f);check(t->depth()==depth,"tablebase depth");return t;
        };
        three=load(3);four=load(4);install_packed_endgame(three);install_packed_endgame(four);
    }
    Position small;small.hand={bit(0),bit(1),bit(2)};optimized_uncached(small);
    reset_solver_metrics(true);
    // Cold root cache, production internal reuse and optional recursive
    // probes. No warm repeat of an identical corpus inside a process.
    // Time each entire evaluate() call; CSV output after timing.
    std::cout<<"cohort,mode,depth,partial,batch,world,wall_ns,cpu_ns,visits,values\n";
    for(auto& c:cases){
        std::uint64_t visits=0;
#ifdef PREFERANS_NODE_COUNT
        auto before=research_search_visits();
#endif
        auto t=Clock::now();auto cpu=std::clock();
        auto values=evaluate(c.p);
        auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count();
        auto cpuns=static_cast<long long>(1e9*(std::clock()-cpu)/CLOCKS_PER_SEC);
#ifdef PREFERANS_NODE_COUNT
        visits=research_search_visits()-before;
#endif
        check(!values.empty(),"empty evaluation");
        if(c.depth==3&&c.cohort==0)for(auto m:values){
            auto [q,g]=play(c.p,m.card);check(m.tricks==g+exhaustive(q),"independent exhaustive mismatch");
        }
        std::cout<<c.cohort<<','<<c.mode<<','<<c.depth<<','<<c.partial<<','<<c.batch<<','<<c.world<<','<<ns<<','<<cpuns<<','<<visits<<',';
        for(auto m:values)std::cout<<m.card<<':'<<m.tricks<<';';
        std::cout<<'\n';
    }
    auto m=solver_metrics();
    std::cerr<<"positions="<<cases.size()<<" root_solves="<<m.solves<<" root_hits="<<m.hits;
    if(on){
        check(three->hits()>0&&four->hits()>0,"tablebase not exercised");
        check(three->misses()==0&&four->misses()==0,"missing exact tablebase position");
        std::cerr<<" hits3="<<three->hits()<<" hits4="<<four->hits()<<" misses3="<<three->misses()<<" misses4="<<four->misses();
    }
#ifdef PREFERANS_NODE_COUNT
    auto hints=research_hint_counts();
    std::cerr<<" hint_matched="<<hints[0]<<" hint_legal="<<hints[1]<<" hint_promoted="<<hints[2]<<" hint_first_cutoffs="<<hints[3];
    check(hints[1]<=hints[0]&&hints[2]<=hints[1]&&hints[3]<=hints[1],"hint counter invariant");
#endif
    std::cerr<<" hash_bytes="<<Preferans::smallHashBytes()<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
