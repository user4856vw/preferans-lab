#include "raspas_public.hpp"
#include <iostream>
#include <chrono>
#include <numeric>
#include <ctime>
using namespace pref;
namespace rr=raspas_public;namespace c=competitive;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
using Clock=std::chrono::steady_clock;
int main(int argc,char** argv){
 try{
    unsigned deals=argc>1?std::stoul(argv[1]):300;
    bool timing=argc<3||std::string(argv[2])!="--no-timing";
    std::mt19937_64 dr(0xd13768926f),ar(0x75192b6d);
    struct Case{rr::View v;std::uint64_t seed;};std::vector<Case> corpus;
    unsigned positions=0,forced=0,exact=0,sampled=0,parallel=0;std::uint64_t vectors=0;
    for(unsigned k=0;k<deals;k++){
        auto d=table_deal(dr(),(k/3)%3);auto cv=static_cast<c::Convention>(k%3);
        std::vector<int> history;rr::View v;auto r=rr::replay(d,cv,history,v);
        while(r.played<30){
            auto seed=rr::decision_seed(ar(),r.played);
            unsigned budget=std::array<unsigned,3>{8,32,128}[(k+r.played)%3];
            auto e=rr::outcomes(v,budget,seed);auto ordinary=rr::choose(v,budget,seed);
            check(e.decision==ordinary&&e.actor==v.actor(),"changed decision");
            rr::Sampler sampler(v);++positions;
            auto moves=rr::legal(v);
            if(std::has_single_bit(moves)){
                ++forced;check(e.rows.empty()&&!e.evaluated&&!ordinary.worlds,"forced move must not run");
            }else{
                check(e.evaluated==moves&&e.rows.size()==ordinary.worlds,"evidence size");
                if(ordinary.exact)++exact;else ++sampled;
                std::mt19937_64 rng(seed);
                // Independent transition path: frozen full-world adapter,
                // which itself projects a local actor turn. No diagnostic code.
                for(unsigned i=0;i<e.rows.size();i++){
                    auto w=sampler.at(ordinary.exact?i:std::uniform_int_distribution<std::uint64_t>(0,sampler.count()-1)(rng));
                    for(Mask m=moves;m;m&=m-1){
                        int card=std::countr_zero(m);auto x=w;c::play_raspas(x,card);
                        while(x.played<30)c::play_raspas(x,c::raspas_bot(x));
                        int sum=0;for(int s=0;s<3;s++){check(e.rows[i][card][s]==x.tricks[s],"reference outcome mismatch");check(x.tricks[s]>=v.tricks[s]&&x.tricks[s]<=10,"invalid totals");sum+=x.tricks[s];}
                        check(sum==10,"conservation");++vectors;
                    }
                }
                for(Mask m=moves;m;m&=m-1){
                    int card=std::countr_zero(m);auto dist=e.distribution(card);
                    check(dist.sums[v.actor()]==ordinary.sums[card],"own sum");
                    unsigned joint=0;for(auto& row:dist.joint)for(auto n:row)joint+=n;
                    check(joint==ordinary.worlds,"joint support");
                    for(int s=0;s<3;s++)check(std::accumulate(dist.marginal[s].begin(),dist.marginal[s].end(),0u)==ordinary.worlds,"marginal support");
                    auto p=e.paired(card,ordinary.card),rev=e.paired(ordinary.card,card);
                    for(int s=0;s<3;s++){
                        int sum=0;unsigned n=0;for(int bin=0;bin<21;bin++){check(p[s][bin]==rev[s][20-bin],"paired antisymmetry");n+=p[s][bin];sum+=(bin-10)*int(p[s][bin]);}
                        check(n==ordinary.worlds&&sum==int(dist.sums[s])-int(e.distribution(ordinary.card).sums[s]),"paired sum");
                        if(card==ordinary.card)check(p[s][10]==ordinary.worlds,"self paired");
                    }
                }
                if(k<48&&r.played%5==0){
                    check(e==rr::outcomes(v,budget,seed,2)&&e==rr::outcomes(v,budget,seed,4),"parallel outcome mismatch");++parallel;
                    auto alt=sampler.at(sampler.count()-1);
                    check(e==rr::outcomes(rr::public_view(alt,v.seen,v.voids),budget,seed),"hidden substitution");
                }
                if(corpus.size()<600&&r.played%3==0)corpus.push_back({v,seed});
            }
            history.push_back(ordinary.card);r=rr::replay(d,cv,history,v);
        }
    }
    std::cout<<"positions="<<positions<<" forced="<<forced<<" exact="<<exact<<" sampled="<<sampled<<" vectors="<<vectors<<" parallel="<<parallel<<'\n';
    if(timing){
      // Balanced same-position timing, optional storage vs no capture.
      for(unsigned budget:{32,128,512})for(int rep=0;rep<4;rep++)for(int j=0;j<2;j++){
        bool capture=(j+rep)%2;auto start=Clock::now();auto cpu=std::clock();std::uint64_t sum=0,bytes=0;
        for(const auto& q:corpus){
            if(capture){auto e=rr::outcomes(q.v,budget,q.seed);sum+=e.decision.card;bytes=std::max<std::uint64_t>(bytes,e.rows.capacity()*sizeof(rr::Outcomes::World));}
            else sum+=rr::choose(q.v,budget,q.seed).card;
        }
        std::cout<<"timing budget="<<budget<<" rep="<<rep<<" capture="<<capture<<" positions="<<corpus.size()<<" wall_ms="<<std::chrono::duration<double,std::milli>(Clock::now()-start).count()<<" cpu_ms="<<1000.0*(std::clock()-cpu)/CLOCKS_PER_SEC<<" max_row_bytes="<<bytes<<" checksum="<<sum<<'\n';
      }
    }
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
