#include "raspas_rollout.hpp"
#include <chrono>
#include <iostream>
using namespace pref;
namespace rr=raspas_rollout;namespace c=competitive;
int main(){
    std::mt19937_64 analysis(8927401);unsigned decisions=0,forced=0,exact=0;
    auto start=std::chrono::steady_clock::now();
    for(int cv=0;cv<3;++cv)for(int deal=0;deal<300;++deal){
        auto d=table_deal(0x9e3779b97f4a7c15ULL*(1+deal+1000*cv),deal%3);
        auto s=rr::replay(d,static_cast<c::Convention>(cv),{});
        while(s.r.played<30){
            auto key=analysis();auto a=rr::decide(rr::project(s),32,key);
            auto legal=c::legal_raspas(s.r);rr::check(legal&bit(a.card),"illegal recommendation");
            if(rr::pop(legal)==1){++forced;rr::check(!a.worlds,"forced move sampled");}
            else{
                ++decisions;exact+=a.exact;rr::Sampler sampler(rr::project(s));
                for(auto rank:{std::uint64_t(0),sampler.count()-1}){
                    auto w=sampler.at(rr::project(s),rank);auto b=rr::decide(rr::project(w),32,key);
                    rr::check(a.card==b.card&&a.sum==b.sum&&a.worlds==b.worlds&&a.exact==b.exact,"hidden world changed analysis");
                }
            }
            s.play(a.card);
        }
        rr::check(s.r.tricks[0]+s.r.tricks[1]+s.r.tricks[2]==10,"trick conservation");
    }
    std::cout<<"decisions="<<decisions<<" forced="<<forced<<" exact="<<exact<<" elapsed_ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()<<'\n';
}
