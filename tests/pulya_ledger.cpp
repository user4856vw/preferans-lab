#include "pulya_ledger.hpp"
#include <iostream>
using namespace pref::pulya;
using C=Convention;
using pref::competitive::Ledger;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<typename F> void rejects(F f,const char* why){
    try{f();}catch(const std::logic_error&){return;}catch(const std::overflow_error&){return;}
    throw std::runtime_error(why);
}
Ledger e(Triple p,Triple m={},Matrix w={}){return {p,m,w};}
void oracle(const Result& r){
    require(std::accumulate(r.total3.begin(),r.total3.end(),std::int64_t{0})==0,"not zero sum");
    for(int i=0;i<3;i++){
        require(std::accumulate(r.pair3[i].begin(),r.pair3[i].end(),std::int64_t{0})==r.total3[i],"pair mismatch");
        for(int j=0;j<3;j++)require(r.pair3[i][j]==-r.pair3[j][i],"pair not antisymmetric");
    }
}
int main(){
    // Research branch regression examples, exact whist thirds.
    for(auto c:{C::Sochi,C::Rostov}){
        auto a=apply_target_deal(c,11,0,e({10,8,8}),e({2,0,0}));
        require(a.after.pool==Triple{11,9,8}&&a.help[0][1]==1&&a.after.whists[0][1]==10,"clockwise help tie");
        require(!target_reached(c,11,a.after.pool),"premature closure");
        require(a.delta.pool==Triple{1,1,0},"help delta");
        auto before=e({10,9,8},{1,2,3});
        a=apply_target_deal(c,10,0,before,e({10,0,0}));
        require(a.after.pool==Triple{10,10,10}&&a.after.mountain==Triple{-6,2,3},"final surplus");
        require(a.help[0][1]==1&&a.help[0][2]==2&&a.surplus[0]==7,"split help");
        require(a.after.whists[0][1]==10&&a.after.whists[0][2]==20,"help whists");
        require(target_reached(c,10,a.after.pool)&&before.pool==Triple{10,9,8},"closure and purity");
        rejects([&]{apply_target_deal(c,10,0,a.after,e({2,0,0}));},"post-closure deal accepted");
        auto all=apply_target_deal(c,10,2,e({9,9,9}),e({2,2,2}));
        require(all.help[2][0]==1&&all.surplus[0]==1&&all.surplus[1]==2,"first hand multi-award sequence");
    }
    auto l=e({18,20,26},{30,40,50});
    require(target_reached(C::Leningrad,20,l.pool)&&!target_reached(C::Leningrad,22,l.pool),"aggregate Leningrad");
    require(calculate(C::Leningrad,l).total3==Thirds{100,-80,-20},"Leningrad example");
    auto a=apply_target_deal(C::Leningrad,20,0,e({18,20,18},{30,40,50}),e({0,0,8}));
    require(a.after.pool==l.pool&&a.help==Matrix{},"Leningrad retained overshoot");
    auto s=e({20,20,20},{12,24,33},{{{0,24,30},{6,0,32},{88,12,0}}});
    require(calculate(C::Sochi,s).total3==Thirds{210,-24,-186},"Sochi example");
    auto fractions=calculate(C::Leningrad,e({2,0,0}));
    require(fractions.total3==Thirds{80,-40,-40},"exact thirds");
    require(calculate(C::Leningrad,e({9,7,7},{12,12,12})).total3==fractions.total3,"amnesty");
    oracle(fractions);
    // Negative raw mountain credit from real Leningrad passout is legal.
    pref::competitive::Raspas r;r.convention=C::Leningrad;r.tricks={0,5,5};
    a=apply_target_deal(C::Leningrad,20,0,e({0,0,0},{3,0,0}),
         pref::competitive::raspas_settlement(r,1,{3,0,0}));
    require(a.after.mountain==Triple{0,20,20}&&a.after.pool==Triple{1,0,0},"native passout credit");
    rejects([]{apply_target_deal(C::Sochi,20,0,e({0,0,0}),e({0,0,0},{-1,0,0}));},"invalid negative mountain accepted");
    rejects([]{apply_target_deal(C::Sochi,20,0,e({0,0,0},{INT32_MAX,0,0}),e({0,0,0},{1,0,0}));},"overflow accepted");
    rejects([]{target_reached(C::Sochi,0,{0,0,0});},"zero target accepted");
    rejects([]{target_reached(static_cast<C>(9),20,{0,0,0});},"unknown profile accepted");
    rejects([]{calculate(C::Sochi,e({0,0,0},{},{{{1,0,0},{0,0,0},{0,0,0}}}));},"self whist accepted");
    std::mt19937 rng(20261207);
    int sessions=0,deals=0;
    for(auto c:{C::Sochi,C::Rostov,C::Leningrad})for(int trial=0;trial<500;trial++){
        Ledger previous{};int target=1+rng()%50,first=trial%3,n=0;
        while(!target_reached(c,target,previous.pool)){
            Ledger raw{};int i=rng()%3,k=(i+1)%3;
            raw.pool[i]=1+rng()%10;raw.mountain[k]=rng()%8;raw.whists[k][i]=rng()%21;
            const auto b=apply_target_deal(c,target,first,previous,raw);
            for(int j=0;j<3;j++){
                require(b.after.pool[j]==previous.pool[j]+b.delta.pool[j],"pool delta");
                require(b.after.mountain[j]==previous.mountain[j]+b.delta.mountain[j],"mountain delta");
                for(int h=0;h<3;h++)require(b.after.whists[j][h]==previous.whists[j][h]+b.delta.whists[j][h],"whist delta");
            }
            require(sum(raw.pool)==sum(b.delta.pool)+sum(b.surplus),"pool award conservation");
            oracle(calculate(c,b.after));
            previous=b.after;first=(first+1)%3;
            require(++n<=3*target,"closure liveness");
        }
        ++sessions;deals+=n;
    }
    std::cout<<"Pulya ledger: fixed examples and validation, "<<sessions<<" complete sessions / "<<deals<<" synthetic deal awards passed\n";
}
