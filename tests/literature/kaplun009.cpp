#include "competitive.hpp"
#include "packed_endgame.hpp"
#include "training.hpp"
#include <bitset>
#include <unordered_map>
#include <set>
#include <sstream>
#include <iostream>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){check(s.size()==2,"bad card");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"bad card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string c;in>>c;)v.push_back(card(c));return v;}
Mask hand(const char* s){Mask h=0;for(int c:seq(s)){check(!(h&bit(c)),"duplicate");h|=bit(c);}return h;}
Position root(){Position p;p.trump=3;p.declarer=0;p.leader=0;
    p.hand={hand("ST SA C8 C9 CT CK CA H8 HJ HA"),hand("S9 SJ SQ C7 CJ CQ DT DQ H7 HQ"),hand("S7 S8 SK D8 DJ DK DA H9 HT HK")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("D9 D7"),"dead");return p;}
// Independent payoff recursion using the public legal-play primitive. A
// continuation is a set of possible payoff vectors, not a single arbitrary
// tie-break. All optimal pure subgame-perfect outcomes are retained, with
// independent selections of off-path continuation equilibria.
using Outcomes=std::bitset<121>; // 11*declarer tricks + second-hand tricks
enum Objective{Coalition,OwnTricks,Lexicographic};
struct Key{std::uint64_t hands;unsigned table;bool operator==(const Key&)const=default;};
struct Hash{std::size_t operator()(Key k)const{return std::hash<std::uint64_t>{}(k.hands^(std::uint64_t(k.table)*0x9e3779b97f4a7c15ull));}};
int remaining(const Position& p){return (std::popcount(p.hand[0])+std::popcount(p.hand[1])+std::popcount(p.hand[2])+p.table.size())/3;}
Key key(const Position& p){
    std::uint64_t h=0;for(int s=0;s<3;++s)for(Mask m=p.hand[s];m;m&=m-1)h|=std::uint64_t(s+1)<<(2*std::countr_zero(m));
    unsigned t=p.leader+3*p.table.size();for(unsigned i=0;i<p.table.size();++i)t+=9*(i?32:1)*p.table[i];return {h,t};
}
struct Oracle{
    Objective objective;std::unordered_map<Key,Outcomes,Hash> memo;
    int utility(int a,int b,int n,int actor)const{
        if(actor==0)return a;
        int own=actor==1?b:n-a-b;
        if(objective==Coalition)return -a;
        // A one-trick change in the primary objective dominates all
        // possible changes in own tricks (at most ten). This is a
        // lexicographic objective, not a tuned numerical tradeoff.
        if(objective==Lexicographic)return -11*a+own;
        return own;
    }
    Outcomes branch(const Position& p,int c){
        auto [q,g]=play(p,c);auto b=solve(q);
        if(q.table.empty()){if(q.leader==0)b<<=11;else if(q.leader==1)b<<=1;}
        return b;
    }
    Outcomes solve(const Position& p){
        int n=remaining(p);if(!n)return Outcomes(1);
        auto k=key(p);auto i=memo.find(k);if(i!=memo.end())return i->second;
        int actor=p.next(),threshold=-1000;Outcomes candidates;
        for(Mask m=legal(p);m;m&=m-1){
            auto b=branch(p,std::countr_zero(m));candidates|=b;int minv=1000;
            for(int a=0;a<=n;++a)for(int j=0;j<=n-a;++j)if(b[11*a+j])minv=std::min(minv,utility(a,j,n,actor));
            check(minv!=1000,"empty child frontier");threshold=std::max(threshold,minv);
        }
        // Each alternative can choose its own equilibrium continuation.
        // To sustain a candidate, no alternative's minimum attainable
        // acting-player utility may exceed that candidate's utility.
        for(int a=0;a<=n;++a)for(int j=0;j<=n-a;++j)if(utility(a,j,n,actor)<threshold)candidates.reset(11*a+j);
        check(candidates.any(),"empty equilibrium frontier");return memo.emplace(k,candidates).first->second;
    }
};
using Payoffs=std::set<std::array<int,3>>;
Payoffs totals(Outcomes b,int n,std::array<int,3> won){
    Payoffs v;for(int a=0;a<=n;++a)for(int j=0;j<=n-a;++j)if(b[11*a+j])v.insert({won[0]+a,won[1]+j,won[2]+n-a-j});return v;
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();auto p=root();
    auto prefix=seq("CA C7 D8 HA H7 H9 H8 HQ");auto r=table_replay(p,0,prefix);
    check(r.p.next()==2&&r.tricks==std::array<int,3>{2,0,0}&&legal(r.p)==hand("HK HT"),"third trick");
    auto a=evaluate(r.p);auto u=evaluate_uncached(r.p);
    check(a.size()==2&&u.size()==2,"candidate count");
    for(unsigned i=0;i<2;++i)check(a[i].card==u[i].card&&a[i].tricks+2==7&&u[i].tricks==a[i].tricks,"native coalition equivalence");
    for(auto objective:{Coalition,OwnTricks,Lexicographic}){
        Oracle oracle{objective};int n=remaining(r.p);
        Payoffs high{{7,1,2},{7,2,1}},low{{7,2,1},{7,3,0}};
        if(objective==OwnTricks){high.insert({8,1,1});low.insert({8,2,0});}
        check(totals(oracle.branch(r.p,card("HK")),n,r.tricks)==high,"HK outcome frontier");
        check(totals(oracle.branch(r.p,card("HT")),n,r.tricks)==low,"HT outcome frontier");
        std::cout<<"AK009 objective="<<objective<<" HK";for(auto t:high)std::cout<<" "<<t[0]<<"/"<<t[1]<<"/"<<t[2];
        std::cout<<" HT";for(auto t:low)std::cout<<" "<<t[0]<<"/"<<t[1]<<"/"<<t[2];std::cout<<" states="<<oracle.memo.size()<<"\n";
    }
    auto path=seq("CA C7 D8 HA H7 H9 H8 HQ HK HT HJ CJ DQ DA C9 CK CQ DJ CT DT S7");
    auto last=table_replay(p,0,path);check(last.tricks==std::array<int,3>{5,1,1}&&last.p.next()==0,"historical prefix");
    Oracle oracle{OwnTricks};check(totals(oracle.solve(last.p),remaining(last.p),last.tricks)==Payoffs{{7,1,2}},"reported continuation feasible");
    // Score only a contract-made comparison, not a full equilibrium in
    // settlement utility. Both whisters meet their one-trick obligation.
    for(auto convention:{competitive::Convention::Sochi,competitive::Convention::Rostov,competitive::Convention::Leningrad}){
        auto b=competitive::rank(7,3);auto good=competitive::settlement(0,b,6,{7,1,2},true,convention);
        auto other=competitive::settlement(0,b,6,{7,2,1},true,convention);
        int stake=competitive::leningrad(convention)?8:4;
        check(good.pool==other.pool&&good.mountain==other.mountain&&good.whists[2][0]-other.whists[2][0]==stake&&other.whists[1][0]-good.whists[1][0]==stake,"individual whist transfer");
    }
    auto info=table_information(r,hand("D9 D7"),false);PreparedSampler sampler(info);
    check(sampler.world_count()==411840,"closed support");
    check(info.forbidden[2]==hand("CA CK CQ CJ CT C9 C8 C7")&&!info.forbidden[0]&&!info.forbidden[1],"public void");
    std::cout<<"AK009 historical replay, coalition tie, separate payoff frontiers, individual scoring and support passed\n";
    if(argc>1){
        auto z=world_estimates(info,2048,2026120109,2,true);
        for(auto m:z.estimates)std::cout<<"card="<<m.card<<" mean="<<m.mean<<" votes="<<m.votes<<" down="<<std::accumulate(m.histogram.begin(),m.histogram.begin()+7,0u)<<" / "<<z.worlds<<"\n";
        // Paired histories and seeds across all mobile budgets. Exact ties
        // counted separately; select_move retains production tie-breaking.
        std::mt19937_64 rng(2026120109);std::vector<std::uint64_t> seeds(256);for(auto& s:seeds)s=rng();
        for(unsigned budget:{8u,32u,128u}){unsigned vote_high=0,mean_high=0,ties=0,mean_ties=0;
            for(auto seed:seeds){auto w=world_estimates(info,budget,seed,2,true);check(w.estimates.size()==2,"sample candidate count");
                vote_high+=select_move(info,w.estimates,DecisionPolicy::Vote,2)==card("HK");
                mean_high+=select_move(info,w.estimates,DecisionPolicy::Mean,2)==card("HK");
                ties+=w.estimates[0].votes==w.estimates[1].votes;mean_ties+=w.estimates[0].mean==w.estimates[1].mean;}
            std::cout<<"budget="<<budget<<" seeds="<<seeds.size()<<" HK_vote="<<vote_high<<" vote_ties="<<ties<<" HK_mean="<<mean_high<<" mean_ties="<<mean_ties<<"\n";
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
