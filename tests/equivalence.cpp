#include "training.hpp"
#include <algorithm>
#include <bit>
#include <iostream>
#include <stdexcept>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
Mask cards(std::initializer_list<int> ids){Mask m=0;for(int c:ids)m|=bit(c);return m;}
int main(){
    // SA=0 SK=1 SQ=2; a dead king may be skipped, an unseen or table king may not.
    InformationSet x;x.own=cards({0,2});x.unseen=cards({8,9,10,11});x.remaining={2,2,2};
    check(equivalent_moves(x)==std::vector<Mask>{x.own},"known dead gap");
    x.unseen=cards({1,8,9,10});
    check(equivalent_moves(x)==std::vector<Mask>{bit(0),bit(2)},"unseen rank blocker");
    x.unseen=cards({8,9,10});x.table={1};x.leader=2;x.remaining={2,2,1};
    check(equivalent_moves(x)==std::vector<Mask>{bit(0),bit(2)},"table rank blocker");
    x.table={8};x.unseen=cards({1,9,10});x.trump=0;
    check(equivalent_moves(x)==std::vector<Mask>{bit(0),bit(2)},"mandatory trump with blocker");
    x.unseen=cards({9,10,11});
    check(equivalent_moves(x)==std::vector<Mask>{x.own},"mandatory trump sequence");
    // All possible legal moves belong to one public class; no false statistical tie.
    InformationSet one;one.own=cards({0,1,2});one.unseen=cards({8,9,10,16,17,18});one.remaining={3,3,3};
    auto a=adaptive_estimates(one,8,128,.05,47,0,DecisionPolicy::Vote);
    check(a.samples==8&&a.certified&&a.estimates.size()==3,"adaptive equivalent-only stopping");
    auto fixed=training_estimates(one,8,47,0);
    for(unsigned i=0;i<fixed.size();++i)
        check(a.estimates[i].card==fixed[i].card&&a.estimates[i].mean==fixed[i].mean&&a.estimates[i].histogram==fixed[i].histogram,"adaptive result preservation");
    // The Kaplun position is fully known here only as an offline fixture.
    Position k;k.hand={cards({2,3,11,15,16,17,18,19,29,31}),
            cards({4,5,6,7,13,14,21,22,23,30}),
            cards({0,1,8,9,10,12,20,24,27,28})};
    k.misere=true;k.declarer=1;
    auto groups=equivalent_moves(k);
    check(groups.size()==6,"Kaplun class count");
    reset_solver_metrics(true);auto km=evaluate(k);auto met=solver_metrics();
    check(km.size()==10&&met.solves+met.hits==6,"Kaplun root work");
    auto kr=evaluate_uncached(k);
    for(unsigned i=0;i<km.size();++i)check(km[i].card==kr[i].card&&km[i].tricks==kr[i].tricks,"Kaplun differential");
    std::mt19937_64 rng(2026120301);
    unsigned positions=0,moves=0,classes=0,public_pairs=0;
    for(int mode=0;mode<6;++mode)for(int trial=0;trial<40;++trial){
        auto p=training_deal(rng(),1+trial%4,std::min(mode,no_trump),mode==5);
        p.declarer=trial%3;p.leader=(trial/3)%3;
        auto initial=p;std::vector<int> path;
        while(legal(p)){
            auto u=evaluate(p),v=evaluate_uncached(p);auto g=equivalent_moves(p);
            Mask union_mask=0;for(auto m:g){check(!(union_mask&m),"overlapping classes");union_mask|=m;}
            check(union_mask==legal(p)&&u.size()==v.size(),"partition/legal mismatch");
            for(unsigned i=0;i<u.size();++i){
                auto [q,w]=play(p,u[i].card);
                check(u[i].card==v[i].card&&u[i].tricks==v[i].tricks&&u[i].tricks==w+exhaustive(q),"exact differential");
            }
            auto info=training_information(initial,path,p.next());
            for(auto group:equivalent_moves(info)){
                bool found=false;for(auto actual:g)if((group&actual)==group)found=true;
                check(found,"information class not subset of actual class");
                public_pairs+=std::popcount(group)-1;
            }
            ++positions;moves+=u.size();classes+=g.size();
            int idx=rng()%u.size();path.push_back(u[idx].card);p=play(p,u[idx].card).first;
        }
    }
    std::cout<<"Kaplun: 10 moves, 6 classes, "<<met.solves<<" solves, "<<met.hits<<" cache hits\n";
    std::cout<<"Exact differential: "<<positions<<" positions, "<<moves<<" moves, "<<classes<<" classes; "<<public_pairs<<" public equivalent alternatives\n";
    std::cout<<"Adaptive equivalent-only: "<<a.samples<<" samples, certified; all checks passed\n";
}
