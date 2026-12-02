#include "raspas_public.hpp"
#include <iostream>
using namespace pref;
namespace rr=raspas_public;namespace c=competitive;
template<class T> concept AcceptsGreedy=requires(const T& t){c::raspas_greedy(t);};
static_assert(AcceptsGreedy<c::RaspasTurn>);
static_assert(!AcceptsGreedy<c::Raspas>);
static_assert(!AcceptsGreedy<Position>);
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
// Frozen independent copy of the pre-refactor decision formula.
int old_led(const c::Raspas& r){unsigned t=r.played/3;return t<2&&!c::rostov(r.convention)?r.talon[t]/8:r.p.table.empty()?-1:r.p.table[0]/8;}
Mask old_legal(const c::Raspas& r){Mask h=r.p.hand[r.p.next()];int s=old_led(r);Mask f=s<0?0:h&(Mask{255}<<(s*8));return f?f:h;}
int old_greedy(const c::Raspas& r){
    Mask m=old_legal(r);int led=old_led(r),winner=-1;
    for(int c:r.p.table)if(c/8==led&&(winner<0||c<winner))winner=c;
    int best=-1,score=-1000;
    for(;m;m&=m-1){int c=std::countr_zero(m);bool loses=led>=0&&(c/8!=led||(winner>=0&&c>winner));int q=loses?100+(7-c%8):c%8;
        if(q>score){score=q;best=c;}}
    return best;
}
void check_view(const rr::View& v,const c::Raspas& r,Mask seen,const std::array<Mask,3>& voids){
    check(v.own==r.p.hand[r.p.next()]&&v.seen==seen&&v.voids==voids,"actor own/history");
    check(v.table==r.p.table&&v.tricks==r.tricks&&v.leader==r.p.leader&&v.played==r.played&&v.first==r.first&&v.convention==r.convention,"public transition");
    for(int i=0;i<3;++i)check(v.remaining[i]==std::popcount(r.p.hand[i]),"public remaining count");
    int reveal=c::rostov(r.convention)?0:r.played<3?1:2;
    for(int i=0;i<2;++i)check(v.talon[i]==(i<reveal?r.talon[i]:-1),"unrevealed talon leaked");
    check(rr::actor_turn(v)==c::actor_turn(r),"turn projection");
    check(rr::legal(v)==old_legal(r)&&c::legal_raspas(r)==old_legal(r),"legal differential");
    check(c::raspas_greedy(rr::actor_turn(v))==old_greedy(r)&&c::raspas_bot(r)==old_greedy(r),"greedy differential");
}
void play(c::Raspas& r,Mask& seen,std::array<Mask,3>& voids,int card){
    int actor=r.p.next(),led=old_led(r);check(old_legal(r)&bit(card),"oracle move illegal");
    c::play_raspas(r,card);if(led>=0&&card/8!=led)voids[actor]|=Mask(255)<<(led*8);seen|=bit(card);
}
int main(int argc,char** argv){try{
    unsigned deals=argc>1?std::stoul(argv[1]):600;
    std::mt19937_64 deal_rng(0x9b7101ac),analysis_rng(0x32aa7b71);
    std::array<unsigned,3> positions{},substitutions{},simulation_steps{},fresh_substitutions{};
    for(unsigned k=0;k<deals;++k){
        int cv=k%3;auto d=table_deal(deal_rng(),(k/3)%3);auto r=c::raspas(d,static_cast<c::Convention>(cv));
        Mask seen=0;std::array<Mask,3> voids{};
        while(r.played<30){
            auto v=rr::public_view(r,seen,voids);check_view(v,r,seen,voids);++positions[cv];
            rr::Sampler sampler(v);
            for(auto rank:{std::uint64_t(0),sampler.count()-1,std::uniform_int_distribution<std::uint64_t>(0,sampler.count()-1)(analysis_rng)}){
                auto w=sampler.at(rank);auto alt=rr::public_view(w,seen,voids);
                check(alt==v,"substituted hidden world changed public input");check_view(alt,w,seen,voids);++substitutions[cv];
            }
            // Every third real turn: continue an independently sampled world.
            // At every simulated actor, reproject and substitute that actor's
            // hidden opponents again. Check histories and the frozen oracle.
            if(r.played%3==0){
                auto w=sampler.at(std::uniform_int_distribution<std::uint64_t>(0,sampler.count()-1)(analysis_rng));
                rr::PublicSimulation sim(w,v);Mask sim_seen=seen;auto sim_voids=voids;
                bool first=true;
                while(!sim.done()){
                    auto sv=sim.view();check_view(sv,w,sim_seen,sim_voids);
                    check(sim.turn()==rr::actor_turn(sv),"simulation policy turn mismatch");
                    rr::Sampler actor_sampler(sv);auto other=actor_sampler.at(actor_sampler.count()-1);
                    auto ov=rr::public_view(other,sim_seen,sim_voids);
                    check(ov==sv&&c::actor_turn(other)==sim.turn(),"simulated actor hidden-world substitution");
                    check(old_greedy(other)==c::raspas_greedy(sim.turn()),"simulated policy invariance");++fresh_substitutions[cv];
                    int x=first?std::countr_zero(old_legal(w)):old_greedy(w);first=false;
                    sim.play(x);play(w,sim_seen,sim_voids,x);
                    check(sim.totals()==w.tricks,"simulation total differential");++simulation_steps[cv];
                }
                check(sim.totals()[0]+sim.totals()[1]+sim.totals()[2]==10,"simulation conservation");
            }
            // Vary the real play trajectories independently of hidden cards.
            Mask m=old_legal(r);unsigned n=std::uniform_int_distribution<unsigned>(0,std::popcount(m)-1)(analysis_rng);
            while(n--)m&=m-1;play(r,seen,voids,std::countr_zero(m));
        }
        check(r.tricks[0]+r.tricks[1]+r.tricks[2]==10,"conservation");
    }
    for(int i=0;i<3;++i)std::cout<<"convention="<<i<<" positions="<<positions[i]<<" substitutions="<<substitutions[i]<<" simulated_steps="<<simulation_steps[i]<<" simulated_actor_substitutions="<<fresh_substitutions[i]<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
