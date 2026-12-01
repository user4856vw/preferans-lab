#include "raspas_rollout.hpp"
#include "raspas_public.hpp"
#include <iostream>
#include <set>
#include <tuple>
#include <chrono>
#include <ctime>
#include <numeric>
using namespace pref;
namespace rr=raspas_public;namespace ref=raspas_rollout;namespace c=competitive;
using Clock=std::chrono::steady_clock;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
using Allocation=std::array<Mask,3>;
static void brute(const rr::View& v,Mask rest,Allocation h,std::set<Allocation>& out){
    if(!rest){
        for(int i=0;i<3;i++)if(std::popcount(h[i])!=v.remaining[i])return;
        out.insert(h);return;
    }
    Mask card=rest&(-rest);rest^=card;
    for(int i=0;i<3;i++)if(i!=v.actor()&&!(v.voids[i]&card)&&std::popcount(h[i])<v.remaining[i]){
        auto next=h;next[i]|=card;brute(v,rest,next,out);
    }
    brute(v,rest,h,out);
}
int main(int argc,char** argv){
    try{
        unsigned deals=argc>1?std::stoul(argv[1]):300;
        bool benchmark=argc<=2||std::string(argv[2])!="--no-timing";
        std::mt19937_64 deal_rng(0x398a01b5),analysis_rng(0x6a2d993e);
        unsigned positions=0,compared=0,exactChecks=0,forced=0;
        std::vector<rr::View> timing;
        for(unsigned k=0;k<deals;k++){
            auto d=table_deal(deal_rng(),k%3);auto cv=static_cast<c::Convention>(k%3);
            std::vector<int> history;rr::View v;
            auto r=rr::replay(d,cv,history,v);
            while(r.played<30){
                auto key=rr::decision_seed(analysis_rng(),r.played);
                rr::Sampler sampler(v);auto alt=sampler.at(sampler.count()-1);
                auto alternate=rr::public_view(alt,v.seen,v.voids);
                check(alternate==v,"hidden-world substitution changed public view");
                check(rr::legal(v)==c::legal_raspas(r)&&rr::legal(v)==c::legal_raspas(alt),"legality mismatch");
                auto one=rr::choose(v,16,key,1);check(rr::legal(v)&bit(one.card),"illegal choice");
                // Differential test against the already validated serial P0
                // implementation; neither the objective nor RNG is tuned.
                auto baseline=ref::decide(ref::replay(d,cv,history),16,key);
                check(one.card==baseline.card&&one.worlds==baseline.worlds&&one.exact==baseline.exact&&one.sums==baseline.sum,"serial reference mismatch");
                check(one==rr::choose(alternate,16,key,1),"hidden-world substitution changed result");
                ++positions;
                if(std::has_single_bit(rr::legal(v))){check(one.worlds==0,"forced move sampled");++forced;}
                else if(k<120&&r.played%4==0){
                    for(unsigned budget:{16,64,128}){
                        auto serial=rr::choose(v,budget,key,1);
                        auto reference=ref::decide(ref::replay(d,cv,history),budget,key);
                        check(serial.card==reference.card&&serial.worlds==reference.worlds&&serial.exact==reference.exact&&serial.sums==reference.sum,"serial reference mismatch at varied budgets");
                        check(serial==rr::choose(v,budget,key,2)&&serial==rr::choose(v,budget,key,4),"parallel mismatch");
                        ++compared;
                    }
                    if(timing.size()<500)timing.push_back(v);
                }
                if(r.played>=24&&k<150){
                    Mask known=0;for(int card:v.talon)if(card>=0)known|=bit(card);
                    Allocation h{};h[v.actor()]=v.own;std::set<Allocation> reference,actual;
                    brute(v,~(known|v.seen|v.own),h,reference);
                    check(reference.size()==sampler.count(),"brute support mismatch");
                    for(std::uint64_t i=0;i<sampler.count();i++)actual.insert(sampler.at(i).p.hand);
                    check(actual==reference,"brute allocation mismatch");
                    ++exactChecks;
                }
                history.push_back(one.card);r=rr::replay(d,cv,history,v);
            }
            check(r.tricks[0]+r.tricks[1]+r.tricks[2]==10,"trick conservation");
        }
        std::cout<<"positions="<<positions<<" forced="<<forced<<" parallel_comparisons="<<compared<<" exhaustive_support_checks="<<exactChecks<<'\n';
        if(!benchmark)return 0;
        std::cout<<"budget,workers,positions,wall_ms,cpu_ms,median_us,p95_us,checksum\n";
        // Paired same public positions and analysis seeds. Rotate order by
        // repetition; timings are exploratory, not mobile calibration.
        for(unsigned budget:{16,64,128,512})for(int rep=0;rep<3;rep++)for(int j=0;j<3;j++){
            unsigned workers=1u<<((j+rep)%3);auto start=Clock::now();auto cpu=std::clock();
            std::vector<double> times;long long sum=0;
            for(unsigned i=0;i<timing.size();i++){
                auto t=Clock::now();auto result=rr::choose(timing[i],budget,rr::decision_seed(12453,i),workers);
                times.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());sum+=result.card;
            }
            double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count(),cpums=1000.0*(std::clock()-cpu)/CLOCKS_PER_SEC;
            std::sort(times.begin(),times.end());check(!times.empty(),"empty timing corpus");
            std::cout<<budget<<','<<workers<<','<<times.size()<<','<<ms<<','<<cpums<<','<<times[times.size()/2]<<','<<times[(times.size()*95+99)/100-1]<<','<<sum<<'\n';
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
