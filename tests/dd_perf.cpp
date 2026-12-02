#include "engine.hpp"
#include "Preferans.h"
#include "dd_experimental.h"
#include <algorithm>
#include <bit>
#include <chrono>
#include <ctime>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
void primitives(){
    unsigned n=0;
    for(unsigned len=1;len<=8;++len){
        unsigned words=1;for(unsigned i=0;i<len;++i)words*=3;
        for(unsigned id=0;id<words;++id){
            unsigned x=id;std::uint32_t code=3u<<(2*len);
            std::array<unsigned,8> digits{};
            for(unsigned i=0;i<len;++i){digits[i]=x%3;x/=3;code|=digits[i]<<(2*i);}
            for(unsigned k=0;k<len;++k){
                std::uint32_t expected=3u<<(2*(len-1));unsigned j=0;
                for(unsigned i=0;i<len;++i)if(i!=k)expected|=digits[i]<<(2*j++);
                check(dd_experimental::remove_card(code,k)==expected,"arithmetic mismatch");++n;
            }
            // Verify every valid suit code in each of the four fields with
            // other fields nonzero; decode the complete 74-bit key.
            for(unsigned field=0;field<4;++field)for(unsigned leader=0;leader<3;++leader){
                std::int32_t codes[]={0x3aaaa,0x35555,0x30000,0x3aaaa};
                codes[field]=code;auto k=dd_experimental::key(codes,leader);
                std::uint64_t lo=std::uint64_t(k.lo)|(std::uint64_t(k.mid)<<32);
                for(unsigned i=0;i<3;++i)check(((lo>>(18*i))&0x3ffff)==unsigned(codes[i]),"packed code mismatch");
                check(((lo>>54)|(std::uint64_t(k.hi&255)<<10))==unsigned(codes[3]),"packed fourth mismatch");
                check((k.hi>>8)==leader,"packed leader mismatch");
            }
        }
    }
    std::cerr<<"card_removal_cases="<<n<<" hash_bytes="<<Preferans::smallHashBytes()<<"\n";
}
struct Case{Position p;int depth,mode,partial,trial;};
int main(int argc,char** argv){try{
    bool quick=argc>1&&std::string(argv[1])=="quick";
    primitives();
    std::mt19937_64 rng(0x71a1ce3d6b202612ULL);
    std::array<int,32> ids;std::iota(ids.begin(),ids.end(),0);
    std::vector<Case> cases;
    for(int mode=0;mode<6;++mode)for(int depth:{3,5,7,9,10})for(int trial=0;trial<(quick?3:12);++trial){
        if(quick&&depth>5)continue;
        std::shuffle(ids.begin(),ids.end(),rng);
        Position p;p.trump=std::min(mode,4);p.misere=mode==5;p.leader=trial%3;p.declarer=(trial/3+mode)%3;
        for(int i=0;i<3*depth;++i)p.hand[i%3]|=bit(ids[i]);
        int partial=trial%3;
        for(int i=0;i<partial;++i){
            Mask m=legal(p);unsigned j=std::uniform_int_distribution<unsigned>(0,std::popcount(m)-1)(rng);while(j--)m&=m-1;
            p=play(p,std::countr_zero(m)).first;
        }
        cases.push_back({p,depth,mode,partial,trial});
    }
    Position small;small.hand={bit(0),bit(1),bit(2)};optimized_uncached(small);
    // Compare every legal root move, not just the optimum. Two paths:
    // new epoch per child vs compatible TT reuse and exact canonical cache.
    // No packed endgame assets in this isolated experiment.
    std::vector<std::vector<Move>> reference;
    std::cout<<"path,mode,depth,partial,trial,wall_ns,cpu_ns,values\n";
    for(int path=0;path<3;++path){
        if(path<2)reset_solver_metrics(true);
        for(unsigned i=0;i<cases.size();++i){
            auto& c=cases[i];auto start=Clock::now();auto cpu=std::clock();
            auto values=path==0?evaluate_uncached(c.p):evaluate(c.p);
            auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
            auto cpuns=1e9*(std::clock()-cpu)/CLOCKS_PER_SEC;
            if(path==0){
                reference.push_back(values);
                if(c.depth==3)for(auto m:values){auto [q,g]=play(c.p,m.card);check(m.tricks==g+exhaustive(q),"independent exhaustive mismatch");}
            }else{
                check(values.size()==reference[i].size(),"candidate count");
                for(unsigned j=0;j<values.size();++j)check(values[j].card==reference[i][j].card&&values[j].tricks==reference[i][j].tricks,"reuse/value mismatch");
            }
            std::cout<<path<<','<<c.mode<<','<<c.depth<<','<<c.partial<<','<<c.trial<<','<<ns<<','<<static_cast<long long>(cpuns)<<',';
            for(auto m:values)std::cout<<m.card<<':'<<m.tricks<<';';
            std::cout<<'\n';
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
