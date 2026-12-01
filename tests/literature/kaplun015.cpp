#include "competitive.hpp"
#include "packed_endgame.hpp"
#include "training.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){check(s.size()==2,"bad card");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"bad card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string c;in>>c;)v.push_back(card(c));return v;}
Mask hand(const char* s){Mask h=0;for(int c:seq(s)){check(!(h&bit(c)),"duplicate");h|=bit(c);}return h;}
Position root(){Position p;p.trump=1;p.declarer=0;p.leader=0;
    p.hand={hand("SA CJ C8 C7 DA H7 H9 HT HJ HQ"),hand("S7 SQ CA CT CK D9 DT DJ DK HA"),hand("S8 S9 ST SK C9 CQ D7 DQ H8 HK")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("SJ D8"),"discard");return p;}
const auto recorded=seq("CJ CA C9 DJ D7 DA C8 CT CQ DQ H9 DT C7 CK H8 HK H7 HA DK S8 HT HJ D9 S9 SA S7 ST HQ SQ SK");
using Totals=std::array<int,3>;
using Key=std::pair<std::array<Mask,3>,unsigned>;
struct Frontier{
    std::map<Key,unsigned> memo;
    // All possible second-hand trick counts under scalar optimal play.
    unsigned solve(const Position& p){
        if(!legal(p))return 1;
        unsigned t=p.leader+3*p.table.size();
        for(unsigned i=0;i<p.table.size();++i)t+=9*(i?32:1)*p.table[i];
        Key key{p.hand,t};if(auto i=memo.find(key);i!=memo.end())return i->second;
        int target=optimized(p);unsigned out=0;
        for(Mask m=legal(p);m;m&=m-1){auto [q,g]=play(p,std::countr_zero(m));if(g+optimized(q)==target)out|=solve(q)<<(q.table.empty()&&q.leader==1);}
        check(out!=0,"empty frontier");return memo.emplace(key,out).first->second;
    }
    std::set<Totals> branch(const TableReplay& r,int c){
        auto [q,g]=play(r.p,c);unsigned s=solve(q)<<(q.table.empty()&&q.leader==1);
        int d=r.tricks[0]+g+optimized(q);std::set<Totals> result;
        for(int k=0;k<=10;++k)if(s&(1u<<k)){int f=r.tricks[1]+k;result.insert({d,f,10-f-d});}
        return result;
    }
};
void compare(const Position& p,int taken,int special=-1,int best=5,int other=6){
    auto a=evaluate(p),b=evaluate_uncached(p);check(a.size()==b.size()&&a.size()==std::popcount(legal(p)),"candidate count");
    for(unsigned i=0;i<a.size();++i){auto m=a[i];check(m.card==b[i].card&&m.tricks==b[i].tricks,"differential mismatch");
        check(taken+m.tricks==(special<0||m.card==special?best:other),"candidate value");}
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();auto p=root();
    auto auction=competitive::replay_auction(0,{0,1,-1,2,-1});
    check(auction.finished&&auction.owner==0&&auction.high==competitive::rank(6,2)&&auction.contract_allowed(competitive::rank(6,1)),"auction replay");
    compare(p,0); // every initial declarer lead has value five
    std::vector<int> path(recorded.begin(),recorded.begin()+3);
    auto r=table_replay(p,0,path);check(r.p.next()==1&&r.tricks==Totals{0,1,0}&&r.p.table.empty(),"second trick");
    check(legal(r.p)==hand("S7 SQ HA D9 DT DJ DK CT CK"),"second lead candidates");
    compare(r.p,0,card("HA"));
    Frontier f;
    auto good=f.branch(r,card("HA")),bad=f.branch(r,card("DJ"));
    check(good==std::set<Totals>{{5,2,3},{5,3,2},{5,4,1}},"ace frontier");
    check(bad==std::set<Totals>{{6,2,2},{6,3,1},{6,4,0}},"diamond frontier");
    path.clear();
    for(unsigned i=0;i<=recorded.size();++i){
        auto a=table_replay(p,0,path);int v=a.tricks[0]+optimized(a.p);
        if(v!=(i<4?5:6)){std::cerr<<"prefix="<<i<<" value="<<v<<"\n";throw std::runtime_error("historical value");}
        if(i<recorded.size())path.push_back(recorded[i]);
    }
    auto end=table_replay(p,0,path);check(end.tricks==Totals{6,2,2}&&!legal(end.p),"complete historical replay");
    auto x=table_information(r,hand("SJ D8"),false);PreparedSampler sampler(x);
    check(x.observer==1&&x.remaining==std::array<int,3>{9,9,9}&&x.forbidden==std::array<Mask,3>{},"closed information");
    check(sampler.world_count()==9237800,"closed support");
    auto o=x;o.forbidden[2]=~r.p.hand[2];PreparedSampler opened(o);
    check(opened.world_count()==55,"open support");
    unsigned actual=0;for(unsigned i=0;i<55;++i){auto w=opened.at(i);check(w.hand[2]==r.p.hand[2],"open defender holding");actual+=w.hand==r.p.hand;}
    check(actual==1,"actual world");
    // Score both defensive participation choices at IDENTICAL trick totals.
    // These are ledger entries only, not a fully closed pool or causal EV.
    for(auto c:{competitive::Convention::Sochi,competitive::Convention::Rostov,competitive::Convention::Leningrad}){
        auto bid=competitive::rank(6,1);int stake=competitive::leningrad(c)?4:2;
        int liability=c==competitive::Convention::Sochi?stake:stake/2;
        auto a=competitive::settlement(0,bid,6,{6,2,2},true,c),b=competitive::settlement(0,bid,2,{6,2,2},true,c);
        check(a.whists[2][0]==2*stake&&b.whists[2][0]==0&&a.mountain[2]==0&&b.mountain[2]==0,"made ledger");
        for(auto t:good){auto w=competitive::settlement(0,bid,6,t,true,c),s=competitive::settlement(0,bid,2,t,true,c);
            check(w.mountain[2]==liability*std::max(0,2-t[2])&&s.mountain[2]==0,"individual whist liability");
            std::cout<<"settlement convention="<<int(c)<<" tricks="<<t[0]<<"/"<<t[1]<<"/"<<t[2]<<" third_both_whists="<<w.whists[2][0]<<" third_pass_whists="<<s.whists[2][0]<<" third_both_mountain="<<w.mountain[2]<<" third_pass_mountain="<<s.mountain[2]<<"\n";}
    }
    std::cout<<"AK015 auction, all thirty plays, unique HA defence, separate payoff frontiers and closed/open supports passed\n";
    if(argc>1){
        auto print=[](const char* label,const WorldEstimate& z){
            for(auto m:z.estimates)std::cout<<label<<" card="<<m.card<<" mean="<<m.mean<<" votes="<<m.votes<<" down="<<std::accumulate(m.histogram.begin(),m.histogram.begin()+6,0u)<<" / "<<z.worlds<<"\n";};
        auto e=world_estimates(o,55,2026120115,0,true);check(e.exact&&e.worlds==55,"open metadata");print("open",e);
        auto w=world_estimates(x,2048,2026120115,0,true);check(!w.exact&&w.worlds==2048,"closed metadata");print("closed",w);
        std::mt19937_64 rng(2026120115);std::array<std::uint64_t,128> seeds{};for(auto& s:seeds)s=rng();
        for(unsigned n:{8u,32u,128u}){std::array<unsigned,32> counts{};unsigned ties=0;
            for(auto seed:seeds){auto z=world_estimates(x,n,seed,0,true);++counts[select_move(x,z.estimates,DecisionPolicy::Vote,0)];
                unsigned top=0,k=0;for(auto m:z.estimates)top=std::max(top,m.votes);for(auto m:z.estimates)k+=m.votes==top;ties+=k>1;}
            std::cout<<"closed budget="<<n<<" ties="<<ties<<" / "<<seeds.size();for(unsigned i=0;i<32;++i)if(counts[i])std::cout<<" card"<<i<<"="<<counts[i];std::cout<<"\n";}
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
