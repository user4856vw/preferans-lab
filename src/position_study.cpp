#include "training.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <bit>
#include <charconv>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
namespace {
std::uint64_t number(std::string_view s,std::uint64_t max){
    std::uint64_t x=0;auto [p,e]=std::from_chars(s.data(),s.data()+s.size(),x);
    if(e!=std::errc{}||p!=s.data()+s.size()||x>max)throw std::invalid_argument("invalid number");return x;
}
int card(std::string_view s){
    if(s.size()!=2)throw std::invalid_argument("card must be suit and rank, e.g. SA or DT");
    auto a=std::string_view("SHDC").find(s[0]),b=std::string_view("AKQJT987").find(s[1]);
    if(a==std::string_view::npos||b==std::string_view::npos)throw std::invalid_argument("invalid card");
    return int(8*a+b);
}
std::string name(int c){return { "SHDC"[c/8],"AKQJT987"[c%8] };}
std::vector<std::string> tokens(std::string s){
    if(s=="-")return {};if(s.empty()||s.back()==',')throw std::invalid_argument("invalid list");
    std::istringstream in(s);std::vector<std::string> out;std::string v;while(std::getline(in,v,','))out.push_back(v);return out;
}
Mask hand(std::string s){Mask h=0;for(auto v:tokens(s)){auto b=bit(card(v));if(h&b)throw std::invalid_argument("duplicate card");h|=b;}return h;}
std::vector<int> table(std::string s){std::vector<int> v;for(auto c:tokens(s))v.push_back(card(c));return v;}
void contract(std::string_view mode,int& trump,bool& misere){
    misere=mode=="M";if(misere||mode=="NT")trump=4;
    else if(mode.size()==1&&std::string_view("SHDC").find(mode[0])!=std::string_view::npos)trump=std::string_view("SHDC").find(mode[0]);
    else throw std::invalid_argument("invalid mode");
}
double ms(Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();}
void equal(const std::vector<Move>& a,const std::vector<Move>& b){
    if(a.size()!=b.size())throw std::logic_error("move mismatch");
    for(unsigned i=0;i<a.size();++i)if(a[i].card!=b[i].card||a[i].tricks!=b[i].tricks)throw std::logic_error("value mismatch");
}
constexpr const char* help=R"(preferans-position: standalone literature-problem evaluator
 dd MODE LEADER DECLARER HAND0 HAND1 HAND2 TABLE REPEATS
 info MODE LEADER DECLARER OBSERVER OWN UNSEEN REMAINING FORBIDDEN0 FORBIDDEN1 FORBIDDEN2 TABLE TAKEN BUDGET SEED
MODE S/H/D/C/NT/M, seats 0..2 in clockwise play order. HAND/OWN/UNSEEN/TABLE/FORBIDDEN: comma-separated cards, e.g. SA,SK,DT, or '-' for empty.
REMAINING: three comma-separated counts of cards still in hands; TABLE cards are not in hand counts. TAKEN: completed declarer tricks.
DD reports uncached reference, cold optimized and warm timings; values are future declarer tricks, not contract points.
INFO uses only provided information, uniform feasible allocations; exactly enumerates when support <= budget. Mean includes TAKEN.
Set PREFERANS_ENDGAME_DIR to the verified tablebase directory for integrated solving.
)";
}
int main(int argc,char** argv){try{
    if(argc==2&&std::string_view(argv[1])=="--help"){std::cout<<help;return 0;}
    if(argc<2)throw std::invalid_argument("missing command");std::string cmd=argv[1];
    if((cmd=="dd"&&argc!=10)||(cmd=="info"&&argc!=16)||(cmd!="dd"&&cmd!="info"))throw std::invalid_argument("wrong arguments");
    load_endgames_from_environment();std::cout<<std::setprecision(10);
    if(cmd=="dd"){
        Position p;contract(argv[2],p.trump,p.misere);p.leader=number(argv[3],2);p.declarer=number(argv[4],2);
        for(int i=0;i<3;++i)p.hand[i]=hand(argv[5+i]);p.table=table(argv[8]);validate(p);
        auto n=number(argv[9],10000);if(!n||!legal(p))throw std::invalid_argument("empty position or repeats");
        // Initialization outside timing; reference resets TT for each child.
        optimized_uncached(p);auto t=Clock::now();auto ref=evaluate_uncached(p);double baseline=ms(t);
        reset_solver_metrics(true);optimized_uncached(p); // reset to known contract, then clear root cache
        reset_solver_metrics(true);t=Clock::now();auto v=evaluate(p);double cold=ms(t);equal(v,ref);
        t=Clock::now();for(unsigned i=0;i<n;++i)equal(evaluate(p),ref);double warm=ms(t)/n;
        bool independent=(std::popcount(p.hand[0])+std::popcount(p.hand[1])+std::popcount(p.hand[2])+p.table.size())/3<=4;
        if(independent)for(auto m:v){auto [q,g]=play(p,m.card);if(exhaustive(q)+g!=m.tricks)throw std::logic_error("independent value mismatch");}
        bool max=(p.next()==p.declarer)!=p.misere;int best=max?-1:11;for(auto m:v)best=max?std::max(best,m.tricks):std::min(best,m.tricks);
        std::cout<<"{\"mode\":\"dd\",\"reference_ms\":"<<baseline<<",\"root_cache_cold_ms\":"<<cold<<",\"warm_ms\":"<<warm<<",\"repeats\":"<<n<<",\"independent_verified\":"<<(independent?"true":"false")<<",\"moves\":[";
        for(unsigned i=0;i<v.size();++i){auto m=v[i];if(i)std::cout<<',';std::cout<<"{\"card\":\""<<name(m.card)<<"\",\"tricks\":"<<m.tricks<<",\"optimal\":"<<(m.tricks==best?"true":"false")<<'}';}
        std::cout<<"]}\n";
    }else{
        InformationSet x;contract(argv[2],x.trump,x.misere);x.leader=number(argv[3],2);x.declarer=number(argv[4],2);x.observer=number(argv[5],2);x.own=hand(argv[6]);x.unseen=hand(argv[7]);
        auto r=tokens(argv[8]);if(r.size()!=3)throw std::invalid_argument("three remaining counts required");
        for(int i=0;i<3;++i){x.remaining[i]=number(r[i],10);x.forbidden[i]=hand(argv[9+i]);}
        x.table=table(argv[12]);int taken=number(argv[13],10);unsigned budget=number(argv[14],10000);auto seed=number(argv[15],~std::uint64_t{0});
        PreparedSampler sampler(x);auto t=Clock::now();auto a=world_estimates(x,budget,seed,taken,true);double elapsed=ms(t);
        std::cout<<"{\"mode\":\"info\",\"feasible_worlds\":"<<sampler.world_count()<<",\"evaluated_worlds\":"<<a.worlds<<",\"exact\":"<<(a.exact?"true":"false")<<",\"elapsed_ms\":"<<elapsed<<",\"recommendations\":{\"vote\":\""<<name(select_move(x,a.estimates,DecisionPolicy::Vote,taken))<<"\",\"mean\":\""<<name(select_move(x,a.estimates,DecisionPolicy::Mean,taken))<<"\",\"zero\":\""<<name(select_move(x,a.estimates,DecisionPolicy::Zero,taken))<<"\"},\"moves\":[";
        for(unsigned i=0;i<a.estimates.size();++i){auto r=a.estimates[i];if(i)std::cout<<',';std::cout<<"{\"card\":\""<<name(r.card)<<"\",\"mean\":"<<r.mean<<",\"zero\":"<<r.zero<<",\"votes\":"<<r.votes<<",\"histogram\":[";
            for(unsigned k=0;k<11;++k){if(k)std::cout<<',';std::cout<<r.histogram[k];}std::cout<<"]}";}
        std::cout<<"]}\n";
    }return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n"<<help;return 1;}}
