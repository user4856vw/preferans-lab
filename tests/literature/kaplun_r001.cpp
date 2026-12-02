#include "raspas_public.hpp"
#include "raspas_rollout.hpp"
#include <iostream>
#include <sstream>
#include <set>
using namespace pref;
namespace rr=raspas_public; namespace ref=raspas_rollout; namespace c=competitive;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(s.size()==2&&a<4&&b<8,"card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string x;in>>x;)v.push_back(card(x));return v;}
Mask hand(const char* s){Mask h=0;for(int x:seq(s)){check(!(h&bit(x)),"duplicate");h|=bit(x);}return h;}
using Totals=std::array<int,3>;
Totals finish(c::Raspas r,int move){c::play_raspas(r,move);while(r.played<30)c::play_raspas(r,c::raspas_bot(r));return r.tricks;}
Totals self_play(c::Raspas r,bool reverse){
    if(r.played==30)return r.tricks;
    int a=r.p.next();Totals best{};int score=11;
    auto m=c::legal_raspas(r);
    while(m){int x=reverse?31-std::countl_zero(m):std::countr_zero(m);m^=bit(x);auto q=r;c::play_raspas(q,x);auto t=self_play(q,reverse);if(t[a]<score){score=t[a];best=t;}}
    return best;
}
int main(){try{
    // Kaplun pp.191-193, example 1. Four-person table with inactive dealer;
    // talon leads mapped to the three active seats in the Sochi play protocol.
    TableDeal d;d.leader=0;
    d.hands={hand("SK HQ HJ H9 H8 DQ D8 CA C9 C7"),hand("SA SQ ST S7 HK DK CQ CJ CT C8"),hand("SJ S8 HA HT H7 DA DT D9 D7 CK")};
    d.talon=hand("DJ S9");d.own_order=seq("SK HQ HJ H9 H8 DQ D8 CA C9 C7 DJ S9");
    Mask all=d.talon;for(auto h:d.hands){check(std::popcount(h)==10&&!(all&h),"deal");all|=h;}check(all==~Mask(0),"deck");
    auto hist=seq("D8 DK DT SK SQ SJ DQ HK D9 C9 C8 CK S8 CA S7 HT");
    rr::View v;auto actual=rr::replay(d,c::Convention::Sochi,hist,v);
    check(v.actor()==0&&v.tricks==Totals{2,1,2}&&rr::legal(v)==hand("HQ HJ H9 H8"),"critical position");
    auto bad=actual,good=actual;
    for(int x:seq("H8 CT HA H9 CJ H7 HJ CQ C7 SA DA HQ ST D7"))c::play_raspas(bad,x);
    // Constructed legal continuation matching the book's stated totals, not a quoted full line.
    for(int x:seq("HQ CT C7 CJ DA CQ D7 HJ SA HA H9 ST H7 H8"))c::play_raspas(good,x);
    check(bad.tricks==Totals{5,1,4}&&good.tricks==Totals{3,5,2}&&bad.played==30&&good.played==30,"book totals");
    rr::Sampler sampler(v);check(sampler.count()==21,"support");
    std::set<std::array<Mask,3>> allocations;unsigned true_count=0;
    auto exact=rr::choose(v,32,1,1);
    check(exact.exact&&exact.worlds==21&&exact.support==21,"exact metadata");
    for(unsigned i=0;i<21;++i){
        auto w=sampler.at(i);allocations.insert(w.p.hand);true_count+=w.p.hand==actual.p.hand;
        auto alt=rr::public_view(w,v.seen,v.voids);check(alt==v&&rr::choose(alt,32,1,1)==exact,"hidden-world invariance");
    }
    check(allocations.size()==21&&true_count==1,"unique worlds");
    std::cout<<"historical=5/1/4 alternative=3/5/2 support=21 baseline="<<c::raspas_bot(actual)<<"\n";
    for(int x:seq("HQ HJ H9 H8")){
        auto q=actual;c::play_raspas(q,x);auto a=self_play(q,false),b=self_play(q,true);
        auto g=finish(actual,x);std::array<unsigned,11> histogram{};
        for(unsigned i=0;i<21;++i)++histogram[finish(sampler.at(i),x)[0]];
        unsigned sum=0;for(unsigned i=0;i<11;++i)sum+=i*histogram[i];
        check(sum==exact.sums[x],"exhaustive rollout sum");
        std::cout<<"card="<<x<<" sum="<<sum<<" actual_greedy="<<g[0]<<" fullinfo_tie_asc="<<a[0]<<" fullinfo_tie_desc="<<b[0]<<" histogram=";
        for(unsigned i=0;i<11;++i)if(histogram[i])std::cout<<i<<":"<<histogram[i]<<",";
        std::cout<<"\n";
    }
    // Known limitation is reported rather than silently turned into a pass
    // criterion for playing strength. No tuning on this external fixture.
    std::cout<<"kaplun_preferred="<<((hand("HQ HJ")&bit(exact.card))?"yes":"NO")<<"\n";
    std::mt19937_64 rng(2026120201);std::array<std::uint64_t,128> seeds{};for(auto& x:seeds)x=rng();
    for(unsigned budget:{8u,32u,128u}){
        std::array<unsigned,32> counts{};
        for(auto seed:seeds){
            auto a=rr::choose(v,budget,seed,1);++counts[a.card];
            auto b=ref::decide(ref::replay(d,c::Convention::Sochi,hist),budget,seed);
            check(a.card==b.card&&a.worlds==b.worlds&&a.exact==b.exact&&a.sums==b.sum,"serial differential");
            check(a==rr::choose(v,budget,seed,2)&&a==rr::choose(v,budget,seed,4),"worker differential");
        }
        std::cout<<"budget="<<budget<<" choices=";for(int x:seq("HQ HJ H9 H8"))std::cout<<x<<":"<<counts[x]<<",";std::cout<<"\n";
    }
    hist.push_back(card("HQ"));hist.push_back(card("CT"));rr::replay(d,c::Convention::Sochi,hist,v);
    auto exit=rr::choose(v,8,1,1);check(exit.support==1&&exit.exact&&exit.card==card("C7"),"exit");
    std::cout<<"exit=7C support=1\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
