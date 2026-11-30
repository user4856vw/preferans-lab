// Independent experimental driver: no changes to the production policy.
#include "engine.hpp"
#include "process_workers.hpp"
#include "packed_endgame.hpp"
#include "training.hpp"
#include "misere_exposure.hpp"
#include "misere_selection.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string_view>
using namespace pref;
namespace {
enum Policy { Vote, Mean, Zero, Policies };
constexpr const char* names[]={"vote","mean","zero"};
// All legal cards evaluated on the same sampled worlds. Counts/sums are exact.
int choose(const InformationSet& x,unsigned n,std::uint64_t seed,Policy policy,int taken){
    return training_bot(x,n,seed,taken,static_cast<DecisionPolicy>(policy));
}
int run(Position p,int tested,Policy policy,unsigned samples,unsigned opponent_samples,std::uint64_t seed,Mask talon=0,Mask discard=0,bool knownDiscard=false,Policy opponent_policy=Vote,bool open_defence=false){
    Mask public_deck=std::popcount(p.hand[0])==10?~Mask{0}:p.hand[0]|p.hand[1]|p.hand[2];
    std::array<Mask,seats> forbidden{};
    // Revealed talon can only remain with declarer or be in the hidden discard.
    if(knownDiscard)for(int i=0;i<seats;++i)if(i!=p.declarer)forbidden[i]=talon;
    int taken=0;const int opening=p.leader;unsigned played=0;std::mt19937_64 seeds(seed);
    while(p.hand[0]||p.hand[1]||p.hand[2]){
        int who=p.next();auto s=seeds();Mask moves=legal(p);int c;
        if(std::has_single_bit(moves))c=std::countr_zero(moves);
        else{
            InformationSet x; x.observer=who;x.leader=p.leader;x.declarer=p.declarer;x.trump=no_trump;x.misere=true;
            x.own=p.hand[who];x.unseen=public_deck&~x.own;
            if(knownDiscard&&who==p.declarer)x.unseen&=~discard;x.table=p.table;x.forbidden=forbidden;
            for(int i=0;i<seats;++i)x.remaining[i]=std::popcount(p.hand[i]);
            if(misere_exposed(open_defence,opening,p.declarer,played)){
                std::array<Mask,seats> public_hands{};
                for(int i=0;i<seats;++i)if(i!=p.declarer)public_hands[i]=p.hand[i];
                constrain_exposed_defenders(x,public_hands);
            }
            c=choose(x,who==tested?samples:opponent_samples,s,who==tested?policy:opponent_policy,taken);
        }
        if(!p.table.empty()&&c/ranks!=p.table[0]/ranks)forbidden[who]|=Mask{255}<<((p.table[0]/ranks)*ranks);
        public_deck&=~bit(c);auto [q,g]=play(p,c);p=std::move(q);taken+=g;++played;
    }
    return taken;
}
struct Moments {
    std::uint64_t n=0;double sum=0,sq=0;
    void add(double x){++n;sum+=x;sq+=x*x;}
    void print(std::ostream& o)const{ o<<"{\"n\":"<<n<<",\"mean\":"; if(n)o<<sum/n;else o<<"null";o<<",\"se\":";if(n>1)o<<std::sqrt(std::max(0.,(sq-sum*sum/n)/(n-1)/n));else o<<"null";o<<'}'; }
};
struct Stats {
    Moments tricks,success,delta_tricks,delta_success,vs_mean_tricks,vs_mean_success;
    // Inputs already averaged over the two defenders of each deal, if applicable.
    void add(double t,double z,double bt,double bz,double mt,double mz,bool defender){
        double sign=defender?1.:-1.;tricks.add(t);success.add(z);
        delta_tricks.add(sign*(t-bt));delta_success.add(-sign*(z-bz));
        vs_mean_tricks.add(sign*(t-mt));vs_mean_success.add(-sign*(z-mz));
    }
    void print(std::ostream& o)const{ o<<"{\"tricks\":";tricks.print(o);o<<",\"zero_rate\":";success.print(o);o<<",\"vs_vote_tricks\":";delta_tricks.print(o);o<<",\"vs_vote_zero\":";delta_success.print(o);o<<",\"vs_mean_tricks\":";vs_mean_tricks.print(o);o<<",\"vs_mean_zero\":";vs_mean_success.print(o);o<<'}'; }
};
struct Options {unsigned deals=10,samples=8,opponents=8,cards=6,pool=0,workers=1;std::uint64_t seed=202611301;std::string csv;Policy opponent_policy=Vote;bool open_defence=false;};
template<class T>T num(std::string_view s){T x{};auto [p,e]=std::from_chars(s.data(),s.data()+s.size(),x);if(e!=std::errc{}||p!=s.data()+s.size())throw std::invalid_argument("invalid unsigned integer");return x;}
constexpr auto help=R"(Preferans Lab — dedicated misere study
Usage: preferans-misere [OPTIONS]
  -d, --deals N      Independent synthetic deals (default 10)
  -n, --samples N    Tested player's samples per decision (default 8)
  -o, --opponents N  Fixed opponent sample count (default 8)
  -c, --cards N      Cards per player, 1–10 (default 6)
  -s, --seed N       Reproducible unsigned 64-bit seed (default 202611301)
      --csv PATH     Optional per-deal outcomes CSV
      --selection-pool N  Select best rank-gap holding from N prebid candidates
                         (1–10000; requires 10 cards; default absent = random).
  -w, --workers N|auto  Linux worker processes (default 1)
  -h, --help         Show help
      --opponent-policy vote|mean|zero (default vote)
      --defence closed|open (default closed; open requires selection pool)
Policies: voting, expected tricks, probability of zero tricks with mean-trick
 tie-break and mean-trick fallback after failure. Three tested seats per deal.
Positive paired deltas always favor tested policy; zero_rate is declarer success.
Defender results are averaged within each deal before estimating uncertainty.
)";
}
int main(int argc,char** argv){try{
    Options o;std::array<bool,10> seen{};
    for(int i=1;i<argc;++i){std::string_view k=argv[i];if(k=="-h"||k=="--help"){std::cout<<help;return 0;}
        int id=k=="-d"||k=="--deals"?0:k=="-n"||k=="--samples"?1:k=="-o"||k=="--opponents"?2:k=="-c"||k=="--cards"?3:k=="-s"||k=="--seed"?4:k=="--csv"?5:k=="--selection-pool"?6:k=="--opponent-policy"?7:k=="--defence"?8:k=="-w"||k=="--workers"?9:-1;
        if(id<0||seen[id]||i+1==argc)throw std::invalid_argument("unknown, duplicate or missing option value");seen[id]=true;std::string_view v=argv[++i];
        switch(id){case 0:o.deals=num<unsigned>(v);break;case 1:o.samples=num<unsigned>(v);break;case 2:o.opponents=num<unsigned>(v);break;case 3:o.cards=num<unsigned>(v);break;case 4:o.seed=num<std::uint64_t>(v);break;case 5:o.csv=v;break;case 6:o.pool=num<unsigned>(v);break;case 7:if(v=="vote")o.opponent_policy=Vote;else if(v=="mean")o.opponent_policy=Mean;else if(v=="zero")o.opponent_policy=Zero;else throw std::invalid_argument("invalid opponent policy");break;case 8:if(v=="open")o.open_defence=true;else if(v=="closed")o.open_defence=false;else throw std::invalid_argument("invalid defence mode");break;case 9:o.workers=parse_workers(v);break;}}
    if(!o.deals||!o.samples||!o.opponents||o.cards<1||o.cards>10)throw std::invalid_argument("invalid configuration");
    if(seen[6]&&(!o.pool||o.pool>10000||o.cards!=10))throw std::invalid_argument("selection pool requires 10 cards and 1–10000 candidates");
    if(o.open_defence&&!o.pool)throw std::invalid_argument("open defence requires selected full post-discard hands");
    load_endgames_from_environment();
    std::mt19937_64 rng(o.seed);std::array<int,deck> ids;std::iota(ids.begin(),ids.end(),0);
    struct Task {std::array<Mask,seats> hands{};Mask prebid=0,talon=0,discard=0;std::array<std::uint64_t,seats> seeds{};};
    struct Result {bool possible=false;int out[seats][Policies]{};};
    std::vector<Task> tasks(o.deals);
    for(unsigned d=0;d<o.deals;++d){
        auto& task=tasks[d];
        if(o.pool){auto deal=misere_selection::selected_deal(o.pool,d%seats,(d/seats)%seats,rng);task.hands=deal.position.hand;task.prebid=deal.prebid;task.talon=deal.talon;task.discard=deal.discard;}
        else{std::shuffle(ids.begin(),ids.end(),rng);for(unsigned i=0;i<o.cards*seats;++i)task.hands[i%seats]|=bit(ids[i]);}
        for(auto& seed:task.seeds)seed=rng();
    }
    auto actual=resolve_workers(o.workers,o.deals);
    if(o.workers!=1)std::fprintf(stderr,"workers: %u (auto capacity %u)\n",actual,available_workers());
    auto position=[&](unsigned d){Position p;p.misere=true;p.trump=no_trump;p.leader=d%seats;p.declarer=(d/seats)%seats;p.hand=tasks[d].hands;return p;};
    auto results=process_deals<Result>(o.deals,actual,[&](unsigned d){
        auto p=position(d);const auto& task=tasks[d];Result r;
        r.possible=optimized(p)==0;
        for(int seat=0;seat<seats;++seat)for(int k=0;k<Policies;++k)
            r.out[seat][k]=run(p,seat,Policy(k),o.samples,o.opponents,task.seeds[seat],task.talon,task.discard,o.pool!=0,o.opponent_policy,o.open_defence);
        return r;
    });
    std::ofstream csv;if(!o.csv.empty()){csv.open(o.csv);if(!csv)throw std::runtime_error("cannot open CSV");csv<<"deal,dd_zero,leader,declarer";for(int seat=0;seat<seats;++seat)for(auto n:names)csv<<",seat"<<seat<<'_'<<n;csv<<",hand0,hand1,hand2,prebid,talon,discard,prebid_gaps,postdiscard_gaps"<<'\n';}
    Stats st[3][2][Policies];std::uint64_t feasible=0;
    for(unsigned d=0;d<o.deals;++d){
        auto p=position(d);const auto& task=tasks[d];auto prebid=task.prebid,talon=task.talon,discard=task.discard;
        bool possible=results[d].possible;feasible+=possible;const auto& out=results[d].out;
        if(csv.is_open()){csv<<d<<','<<possible<<','<<p.leader<<','<<p.declarer;for(auto& row:out)for(int t:row)csv<<','<<t;for(auto h:p.hand)csv<<','<<h;
            csv<<','<<prebid<<','<<talon<<','<<discard<<','<<misere_selection::rank_gaps(prebid,~prebid)<<','<<misere_selection::rank_gaps(p.hand[p.declarer],~(prebid|talon))<<'\n';}
        for(int role=0;role<2;++role){double t[Policies]{},z[Policies]{};for(int seat=0;seat<seats;++seat)if((seat!=p.declarer)==bool(role))for(int k=0;k<Policies;++k){t[k]+=out[seat][k];z[k]+=out[seat][k]==0;}
            for(int k=0;k<Policies;++k){t[k]/=role?2:1;z[k]/=role?2:1;}
            for(int k=0;k<Policies;++k)for(int g:{0,possible?1:2})st[g][role][k].add(t[k],z[k],t[Vote],z[Vote],t[Mean],z[Mean],role);}
    }
    if(csv.is_open()){csv.flush();if(!csv)throw std::runtime_error("CSV write failed");}
    std::cout<<std::setprecision(12)<<"{\"deals\":"<<o.deals<<",\"cards\":"<<o.cards<<",\"samples\":"<<o.samples<<",\"opponent_samples\":"<<o.opponents<<",\"opponent_policy\":\""<<names[o.opponent_policy]<<"\",\"defence\":\""<<(o.open_defence?"open":"closed")<<"\",\"seed\":"<<o.seed<<",\"selection_pool\":"<<o.pool<<",\"dd_zero_deals\":"<<feasible<<",\"groups\":{";
    const char* groups[]={"all","dd_zero_possible","dd_zero_impossible"};const char* roles[]={"declarer","defender"};
    for(int g=0;g<3;++g){if(g)std::cout<<',';std::cout<<'"'<<groups[g]<<"\":{";for(int r=0;r<2;++r){if(r)std::cout<<',';std::cout<<'"'<<roles[r]<<"\":{";for(int k=0;k<Policies;++k){if(k)std::cout<<',';std::cout<<'"'<<names[k]<<"\":";st[g][r][k].print(std::cout);}std::cout<<'}';}std::cout<<'}';}std::cout<<"}}\n";return 0;
}catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<"\nUse -h for help.\n";return 1;}}
