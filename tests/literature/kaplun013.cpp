#include "competitive.hpp"
#include "packed_endgame.hpp"
#include "training.hpp"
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
Position root(){Position p;p.trump=3;p.declarer=1;p.leader=0;
    p.hand={hand("S8 S9 CA C7 D7 D8 D9 DT H8 HT"),hand("SA SQ SJ CK CQ CT C9 HA HK HJ"),hand("SK ST S7 C8 CJ DA DK HQ H9 H7")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("DQ DJ"),"discard");return p;}
const auto recorded=seq("D7 C9 DA SA S7 S8 SJ ST S9 SQ SK C7 D8 CT DK HA H7 H8 HK H9 HT");
std::vector<int> prefix(unsigned n){return {recorded.begin(),recorded.begin()+n};}
using Totals=std::array<int,3>;
using Key=std::pair<std::array<Mask,3>,unsigned>;
struct Frontier{
    std::map<Key,unsigned> memo;
    // Bit k represents k future tricks for first hand in a continuation
    // optimal for the existing declarer-vs-coalition objective.
    unsigned solve(const Position& p){
        if(!legal(p))return 1;
        unsigned t=p.leader+3*p.table.size();
        for(unsigned i=0;i<p.table.size();++i)t+=9*(i?32:1)*p.table[i];
        Key key{p.hand,t};if(auto i=memo.find(key);i!=memo.end())return i->second;
        int target=optimized(p);unsigned out=0;
        for(Mask m=legal(p);m;m&=m-1){auto [q,g]=play(p,std::countr_zero(m));if(g+optimized(q)==target)out|=solve(q)<<(q.table.empty()&&q.leader==0);}
        check(out!=0,"empty frontier");return memo.emplace(key,out).first->second;
    }
    std::set<Totals> branch(const TableReplay& r,int c){
        auto [q,g]=play(r.p,c);unsigned s=solve(q)<<(q.table.empty()&&q.leader==0);
        int d=r.tricks[1]+g+optimized(q);std::set<Totals> result;
        for(int k=0;k<=10;++k)if(s&(1u<<k)){int f=r.tricks[0]+k;result.insert({f,d,10-f-d});}
        return result;
    }
};
void compare(const TableReplay& r,std::initializer_list<std::pair<int,int>> expected){
    auto a=evaluate(r.p),b=evaluate_uncached(r.p);check(a.size()==expected.size()&&a.size()==b.size(),"candidate count");
    for(unsigned i=0;i<a.size();++i){auto m=a[i];check(m.card==b[i].card&&m.tricks==b[i].tricks,"differential mismatch");
        auto j=std::find_if(expected.begin(),expected.end(),[&](auto v){return v.first==m.card;});check(j!=expected.end()&&r.tricks[1]+m.tricks==j->second,"candidate value");}
}
void diagnostic(const char* label,const InformationSet& x,unsigned taken,unsigned budget){
    PreparedSampler sampler(x);
    auto z=world_estimates(x,budget,2026120113,taken,true);
    check(z.exact&&z.worlds==sampler.world_count(),"exact diagnostic metadata");
    for(auto m:z.estimates)std::cout<<label<<" card="<<m.card<<" mean="<<m.mean<<" votes="<<m.votes<<" down="<<std::accumulate(m.histogram.begin(),m.histogram.begin()+6,0u)<<" / "<<z.worlds<<"\n";
    std::mt19937_64 rng(2026120113);std::array<std::uint64_t,128> seeds{};for(auto& s:seeds)s=rng();
    for(unsigned n:{8u,32u,128u}){std::array<unsigned,32> counts{};unsigned ties=0;
        for(auto seed:seeds){auto w=world_estimates(x,n,seed,taken,true);++counts[select_move(x,w.estimates,DecisionPolicy::Vote,taken)];
            unsigned top=0,k=0;for(auto m:w.estimates)top=std::max(top,m.votes);for(auto m:w.estimates)k+=m.votes==top;ties+=k>1;}
        std::cout<<label<<" budget="<<n<<" ties="<<ties<<" / "<<seeds.size();for(unsigned c=0;c<32;++c)if(counts[c])std::cout<<" card"<<c<<"="<<counts[c];std::cout<<"\n";}
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();auto p=root();
    // At the previous prefix it is declarer's turn: maximize, not minimize.
    auto before=table_replay(p,0,prefix(6));
    check(before.p.next()==1&&before.tricks[1]==2,"pre-third-lead actor");
    compare(before,{{card("SQ"),6},{card("SJ"),6},{card("HA"),7},{card("HK"),7},{card("HJ"),5},{card("CK"),6},{card("CQ"),6},{card("CT"),6}});
    auto r=table_replay(p,0,prefix(7));check(r.p.next()==2&&r.tricks==Totals{0,2,0}&&r.p.table==seq("SJ"),"third trick");
    compare(r,{{card("SK"),6},{card("ST"),8}});
    auto q=table_replay(p,0,prefix(12));check(q.p.next()==0&&q.tricks==Totals{1,3,0}&&q.p.table.empty(),"fifth trick");
    compare(q,{{card("CA"),7},{card("H8"),8},{card("HT"),8},{card("DT"),8},{card("D9"),8},{card("D8"),8}});
    Frontier f;
    check(f.branch(r,card("SK"))==std::set<Totals>{{2,6,2}},"king payoff frontier");
    check(f.branch(r,card("ST"))==std::set<Totals>{{1,8,1},{2,8,0}},"duck payoff frontier");
    check(f.branch(q,card("CA"))==std::set<Totals>{{2,7,1}},"ace payoff frontier");
    for(int c:seq("H8 HT DT D9 D8"))check(f.branch(q,c)==std::set<Totals>{{2,8,0}},"non-ace payoff frontier");
    // Attribution must allow declarer misplays to offset defender errors.
    const std::array<int,16> expected={7,6,8,8,7,7,7,8,8,8,8,8,8,8,8,8}; // prefixes 6..21
    for(unsigned i=6;i<=recorded.size();++i){auto a=table_replay(p,0,prefix(i));int actual=a.tricks[1]+optimized(a.p);if(actual!=expected[i-6]){std::cerr<<"prefix="<<i<<" actor="<<a.p.next()<<" expected="<<expected[i-6]<<" actual="<<actual<<"\n";throw std::runtime_error("historical prefix value");}}
    auto last=table_replay(p,0,recorded);check(last.tricks==Totals{1,6,0}&&last.p.next()==1,"recorded seventh trick");
    // The source stops here. Find a legal completion with the reported
    // result, not a purported transcription of the unrecorded suffix.
    auto path=recorded;while(legal(last.p)){auto a=evaluate(last.p);auto best=a.front();bool max=last.p.next()==1;for(auto v:a)if(max?v.tricks>best.tricks:v.tricks<best.tricks)best=v;
        path.push_back(best.card);last=table_replay(p,0,path);}
    check(last.tricks==Totals{2,8,0},"reported final totals");
    for(auto c:{competitive::Convention::Sochi,competitive::Convention::Rostov,competitive::Convention::Leningrad}){
        auto bid=competitive::rank(6,3);auto a=competitive::settlement(1,bid,5,{2,7,1},true,c),b=competitive::settlement(1,bid,5,{2,8,0},true,c);
        int stake=competitive::leningrad(c)?4:2,liability=c==competitive::Convention::Sochi?stake:stake/2;
        check(a.pool==b.pool&&a.whists[0]==b.whists[0]&&a.mountain[0]==b.mountain[0],"first hand unchanged entries");
        check(a.whists[2][1]-b.whists[2][1]==stake&&b.mountain[2]-a.mountain[2]==liability,"third hand loss");
        std::cout<<"settlement convention="<<int(c)<<" partner_lost_whists="<<stake<<" partner_added_mountain="<<liability<<" first_direct_entries_unchanged=1\n";
    }
    auto x=table_information(r,hand("DQ DJ"),false),y=table_information(q,hand("DQ DJ"),false);
    PreparedSampler sx(x),sy(y);
    check(x.observer==2&&x.forbidden[1]==(255u<<16)&&!x.forbidden[0]&&!x.forbidden[2],"third trick information");
    check(y.observer==0&&y.forbidden[1]==(255u<<16)&&y.forbidden[0]==255u&&!y.forbidden[2],"fifth trick information");
    check(sx.world_count()==35640&&sy.world_count()==12936,"support sizes");
    // Exact shape counts using only the actual observer's information.
    // SA and SJ are public; count remaining spades in sampled declarer hand.
    std::array<unsigned,5> shapes{};
    for(std::uint64_t i=0;i<sx.world_count();++i)++shapes.at(2+std::popcount(sx.at(i).hand[1]&255u));
    check(shapes==std::array<unsigned,5>{0,0,5400,18900,11340},"spade shape support");
    std::cout<<"AK013 actual values, historical replay, separate defender payoffs, ledger and closed supports passed\n";
    if(argc>1){
        // All 35,640 hidden worlds and both legal responses, partitioned by
        // original spade length. Uniform weights, NOT auction likelihood.
        std::array<std::array<std::array<unsigned,11>,2>,5> hist{};
        for(std::uint64_t i=0;i<sx.world_count();++i){auto w=sx.at(i);unsigned n=2+std::popcount(w.hand[1]&255u);auto a=evaluate(w);
            check(a.size()==2&&a[0].card==card("SK")&&a[1].card==card("ST"),"shape candidates");
            for(unsigned j=0;j<2;++j)++hist[n][j][2+a[j].tricks];}
        for(unsigned n=2;n<=4;++n)for(unsigned j=0;j<2;++j){auto h=hist[n][j];unsigned sum=0;for(unsigned i=0;i<h.size();++i)sum+=i*h[i];
            std::cout<<"shape="<<n<<" card="<<(j?"ST":"SK")<<" mean="<<double(sum)/shapes[n]<<" down="<<std::accumulate(h.begin(),h.begin()+6,0u)<<" / "<<shapes[n]<<"\n";}
        diagnostic("third",x,2,35640);diagnostic("fifth",y,3,12936);
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
