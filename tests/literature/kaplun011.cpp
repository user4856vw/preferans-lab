#include "table_game.hpp"
#include "training.hpp"
#include "packed_endgame.hpp"
#include <iostream>
#include <sstream>
#include <numeric>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){check(s.size()==2,"bad card");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"bad card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string c;in>>c;)v.push_back(card(c));return v;}
Mask hand(const char* s){Mask h=0;for(int c:seq(s)){check(!(h&bit(c)),"duplicate");h|=bit(c);}return h;}
Position root(){Position p;p.trump=2;p.declarer=1;p.leader=0;
    p.hand={hand("SA CT C9 C8 C7 D9 HA HJ H9 H7"),hand("SK SQ S8 S7 CA CK DQ DJ DT D8"),hand("SJ ST S9 CQ DA DK D7 HK HQ H8")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("HT CJ"),"discard");return p;}
const auto recorded=seq("SA S7 S9 C7 CA CQ DQ DK D9 ST C8 SK DJ DA H7 HK H9");
std::vector<int> prefix(unsigned n){return {recorded.begin(),recorded.begin()+n};}
int total(const TableReplay& r,int c){auto [q,g]=play(r.p,c);return r.tricks[r.p.declarer]+g+optimized(q);}
void compare(const Position& p,int taken,const std::vector<std::pair<int,int>>& expected){
    auto a=evaluate(p),b=evaluate_uncached(p);check(a.size()==expected.size()&&b.size()==a.size(),"candidate count");
    for(unsigned i=0;i<a.size();++i){check(a[i].card==b[i].card&&a[i].tricks==b[i].tricks,"cached/uncached mismatch");auto j=std::find_if(expected.begin(),expected.end(),[&](auto v){return v.first==a[i].card;});check(j!=expected.end()&&taken+a[i].tricks==j->second,"candidate value");}
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();auto p=root();
    std::vector<std::pair<int,int>> opening;for(int c:seq("SA HA HJ H9 H7 D9 CT C9 C8 C7"))opening.push_back({c,c/8==1?4:5});
    compare(p,0,opening);
    // Control the seating variable without changing the leader's hand or
    // declarer's holding. This is a counterfactual, not a recorded deal.
    auto swapped=p;std::swap(swapped.hand[1],swapped.hand[2]);swapped.declarer=2;validate(swapped);compare(swapped,0,opening);
    auto r=table_replay(p,0,prefix(3));check(r.tricks==std::array<int,3>{1,0,0}&&r.p.next()==0,"first trick");
    std::vector<std::pair<int,int>> second;for(int c:seq("HA HJ H9 H7 D9 CT C9 C8 C7"))second.push_back({c,c/8==1?5:6});
    compare(r.p,0,second);
    auto q=table_replay(p,0,prefix(9));check(q.tricks==std::array<int,3>{1,1,1}&&q.p.next()==2,"third trick");
    std::vector<std::pair<int,int>> fourth;for(int c:seq("SJ ST HK HQ H8 DA D7"))fourth.push_back({c,c/8==1?6:7});
    compare(q.p,1,fourth);
    // Record the best-achievable total at each historical prefix, so
    // declarer mistakes cannot be mistaken for defensive mistakes.
    const std::array<int,18> values={4,5,5,5,6,6,6,6,6,6,7,7,7,7,7,7,7,7};
    for(unsigned i=0;i<=recorded.size();++i){
        auto a=table_replay(p,0,prefix(i));check(a.tricks[1]+optimized(a.p)==values[i],"prefix minimax value");
        if(i<recorded.size())check(total(a,recorded[i])==values[i+1],"historical action value");
    }
    auto last=table_replay(p,0,recorded);check(last.tricks==std::array<int,3>{1,2,2}&&last.p.next()==1&&legal(last.p)==hand("DT D8"),"last partial trick");
    // All remaining tricks can be won by declarer. Complete using a
    // deterministic optimal policy only to verify source final totals,
    // never claim the unrecorded suffix was the actual history.
    auto path=recorded;while(legal(last.p)){
        auto a=evaluate(last.p);bool max=last.p.next()==1;auto best=a.front();for(auto v:a)if(max?v.tricks>best.tricks:v.tricks<best.tricks)best=v;
        path.push_back(best.card);last=table_replay(p,0,path);
    }
    check(last.tricks==std::array<int,3>{1,7,2},"source totals");
    auto x=table_information(table_replay(p,0,{}),hand("HT CJ"),false);PreparedSampler closed(x);
    check(closed.world_count()==42678636,"closed support");
    auto o=x;o.forbidden[2]=~p.hand[2];PreparedSampler opened(o);
    check(opened.world_count()==66,"open support");
    unsigned found=0;for(unsigned i=0;i<opened.world_count();++i){auto w=opened.at(i);check(w.hand[2]==p.hand[2],"open defender holding");found+=w.hand==p.hand;}check(found==1,"actual world");
    // Third hand is the whister; with both hands exposed the first-hand
    // move can be evaluated by its controller. This fixture uses only
    // a diagnostic explicit constraint, not misere exposure APIs.
    std::cout<<"AK011 opening/seat-swap/prefix values passed: 4 -> 5 after SA -> 6 after C7 -> 7 after ST; support 42678636 closed, 66 open\n";
    if(argc>1){
        auto print=[&](const char* label,const WorldEstimate& z){for(auto m:z.estimates)std::cout<<label<<" card="<<m.card<<" mean="<<m.mean<<" votes="<<m.votes<<" down="<<std::accumulate(m.histogram.begin(),m.histogram.begin()+6,0u)<<" / "<<z.worlds<<"\n";};
        auto e=world_estimates(o,66,2026120111,0,true);check(e.exact&&e.worlds==66,"open exact metadata");print("open",e);
        auto w=world_estimates(x,128,2026120111,0,true);check(!w.exact&&w.worlds==128,"closed sampled metadata");print("closed",w);
        // Same observer holding and independent reproducible seed bank.
        // Modest pilot only: opening play is the expensive stage.
        std::mt19937_64 rng(2026120111);std::array<std::uint64_t,16> seeds{};for(auto& s:seeds)s=rng();
        for(unsigned budget:{8u,32u,128u}){unsigned hearts=0,aces=0,other=0,ties=0;
            for(auto seed:seeds){auto w=world_estimates(x,budget,seed,0,true);int c=select_move(x,w.estimates,DecisionPolicy::Vote,0);hearts+=c/8==1;aces+=c==card("SA");other+=c/8!=1&&c!=card("SA");
                unsigned top=0,n=0;for(auto m:w.estimates)top=std::max(top,m.votes);for(auto m:w.estimates)n+=m.votes==top;ties+=n>1;}
            std::cout<<"closed budget="<<budget<<" seeds="<<seeds.size()<<" heart="<<hearts<<" SA="<<aces<<" other="<<other<<" top_ties="<<ties<<"\n";
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
