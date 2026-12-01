#include "competitive.hpp"
#include "packed_endgame.hpp"
#include "training.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <numeric>
#include <sstream>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){check(s.size()==2,"bad card");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"bad card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string c;in>>c;)v.push_back(card(c));return v;}
Mask hand(const char* s){Mask h=0;for(int c:seq(s)){check(!(h&bit(c)),"duplicate");h|=bit(c);}return h;}
Position root(){Position p;p.trump=1;p.declarer=2;p.leader=0;
    p.hand={hand("S9 CT CJ CQ CA D8 HK HQ HJ HT"),hand("S7 ST SJ SA C7 C8 C9 CK DT D7"),hand("SK DA DK DQ DJ D9 HA H7 H8 H9")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("SQ S8"),"discard");return p;}
const auto recorded=seq("HK D7 HA DA D8 DT DK HQ C7 HJ C8 H7 HT S7 H8 CA C9 H9 DQ S9 ST DJ CT SJ D9 CJ CK SK CQ SA");
void opening(const Position& p,bool alternative,bool ace_discarded){
    auto a=evaluate(p),b=evaluate_uncached(p);check(a.size()==10&&b.size()==a.size(),"opening candidate count");
    for(unsigned i=0;i<a.size();++i){
        auto m=a[i];check(m.card==b[i].card&&m.tricks==b[i].tricks,"opening differential");
        int expected=alternative?(ace_discarded||m.card/8==1?6:7):(m.card/8==0||m.card/8==3?5:6);
        if(m.tricks!=expected){std::cerr<<"opening card="<<m.card<<" actual="<<m.tricks<<" expected="<<expected<<"\n";throw std::runtime_error("opening value");}
    }
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();auto p=root();
    // Public auction as printed; first hand holds equal bids from earlier seat.
    auto auction=competitive::replay_auction(0,{0,-1,1,1,2,2,3,-1});
    check(auction.finished&&auction.owner==2&&auction.high==competitive::rank(6,1),"auction replay");
    check(auction.contract_allowed(competitive::rank(6,1))&&auction.contract_allowed(competitive::rank(7,2)),"alternative contracts");
    opening(p,false,false);
    std::vector<int> path;auto r=table_replay(p,0,path);
    check(optimized(p)==5,"root value");
    for(unsigned i=0;i<recorded.size();++i){
        path.push_back(recorded[i]);r=table_replay(p,0,path);
        int v=r.tricks[2]+optimized(r.p);
        if(v!=6){std::cerr<<"prefix="<<i+1<<" value="<<v<<"\n";throw std::runtime_error("historical value");}
    }
    check(r.tricks==std::array<int,3>{3,1,6}&&!legal(r.p),"recorded totals");
    Mask twelve=p.hand[2]|hand("SQ S8");Mask hearts=twelve&(255u<<8);unsigned pairs=0;
    for(Mask a=hearts;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        Mask dead=bit(std::countr_zero(a))|bit(std::countr_zero(b));
        Position q=p;q.trump=2;q.hand[2]=twelve&~dead;validate(q);
        opening(q,true,bool(dead&hand("HA")));check(optimized(q)==6,"7D alternative value");++pairs;
    }
    check(pairs==6,"six heart discard pairs");
    auto x=table_information(table_replay(p,0,{}),hand("SQ S8"),false);PreparedSampler sampler(x);
    check(sampler.world_count()==42678636,"closed support");
    auto exposed=x;exposed.forbidden[1]=~p.hand[1];PreparedSampler open(exposed);check(open.world_count()==66,"open support");
    unsigned actual=0;for(unsigned i=0;i<66;++i){auto w=open.at(i);check(w.hand[1]==p.hand[1],"exposed hand");actual+=w.hand==p.hand;}check(actual==1,"actual world");
    std::cout<<"AK014 auction, ten historical opening leads, all thirty prefix values, six alternative heart-discard pairs and information boundaries passed\n";
    if(argc>1){
        auto print=[](const char* label,const WorldEstimate& z){
            for(auto m:z.estimates)std::cout<<label<<" card="<<m.card<<" mean="<<m.mean<<" votes="<<m.votes<<" down="<<std::accumulate(m.histogram.begin(),m.histogram.begin()+6,0u)<<" / "<<z.worlds<<"\n";};
        auto e=world_estimates(exposed,66,2026120114,0,true);check(e.exact&&e.worlds==66,"open exact metadata");print("open",e);
        auto w=world_estimates(x,512,2026120114,0,true);check(!w.exact&&w.worlds==512,"closed sampled metadata");print("closed",w);
        std::mt19937_64 rng(2026120114);std::array<std::uint64_t,32> seeds{};for(auto& s:seeds)s=rng();
        for(unsigned budget:{8u,32u,128u}){std::array<unsigned,4> count{};unsigned ties=0;
            for(auto seed:seeds){auto w=world_estimates(x,budget,seed,0,true);++count[select_move(x,w.estimates,DecisionPolicy::Vote,0)/8];unsigned top=0,n=0;for(auto m:w.estimates)top=std::max(top,m.votes);for(auto m:w.estimates)n+=m.votes==top;ties+=n>1;}
            std::cout<<"closed budget="<<budget<<" spade="<<count[0]<<" heart="<<count[1]<<" diamond="<<count[2]<<" club="<<count[3]<<" ties="<<ties<<" / "<<seeds.size()<<"\n";
        }
        // Full-information counterfactual only: every two-card discard from
        // the SAME twelve cards, with either of Kaplun's proposed contracts.
        // This is an upper reference, not a recommendation with hidden hands.
        for(int trump:{1,2}){std::array<unsigned,11> histogram{};int best=-1;unsigned n=0;
            for(Mask a=twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){Mask dead=bit(std::countr_zero(a))|bit(std::countr_zero(b));
                Position q=p;q.trump=trump;q.hand[2]=twelve&~dead;validate(q);int v=optimized(q);++histogram.at(v);best=std::max(best,v);++n;
                std::cout<<"discard trump="<<trump<<" cards="<<std::countr_zero(a)<<","<<std::countr_zero(b)<<" DD="<<v<<"\n";}
            check(n==66,"all discard pairs");std::cout<<"contract trump="<<trump<<" best="<<best<<" histogram=";
            for(unsigned i=0;i<histogram.size();++i)if(histogram[i])std::cout<<i<<":"<<histogram[i]<<";";std::cout<<"\n";
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
