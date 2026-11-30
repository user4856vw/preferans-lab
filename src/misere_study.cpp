// Independent experimental driver: no changes to the production policy.
#include "engine.hpp"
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
    struct Value { int card; std::uint64_t votes=0,sum=0,zeros=0; };
    std::vector<Value> v; std::mt19937_64 rng(seed);
    bool defender=x.observer!=x.declarer;
    for(unsigned i=0;i<n;++i){
        auto moves=evaluate(sample(x,rng));
        if(i==0)for(auto m:moves)v.push_back({m.card});
        int best=defender?0:10;
        for(auto m:moves)best=defender?std::max(best,m.tricks):std::min(best,m.tricks);
        for(std::size_t j=0;j<v.size();++j){
            if(moves[j].card!=v[j].card)throw std::logic_error("inconsistent legal moves");
            v[j].sum+=moves[j].tricks; v[j].votes+=moves[j].tricks==best; v[j].zeros+=moves[j].tricks==0;
        }
    }
    auto better=[&](const Value& a,const Value& b){
        if(policy==Vote)return a.votes>b.votes;
        if(policy==Zero && taken==0 && a.zeros!=b.zeros)return defender?a.zeros<b.zeros:a.zeros>b.zeros;
        return defender?a.sum>b.sum:a.sum<b.sum;
    };
    auto best=v.front();for(auto a:v)if(better(a,best))best=a;return best.card;
}
int run(Position p,int tested,Policy policy,unsigned samples,unsigned opponent_samples,std::uint64_t seed){
    Mask public_deck=std::popcount(p.hand[0])==10?~Mask{0}:p.hand[0]|p.hand[1]|p.hand[2];
    std::array<Mask,seats> forbidden{};int taken=0;std::mt19937_64 seeds(seed);
    while(p.hand[0]||p.hand[1]||p.hand[2]){
        int who=p.next();auto s=seeds();Mask moves=legal(p);int c;
        if(std::has_single_bit(moves))c=std::countr_zero(moves);
        else{
            InformationSet x; x.observer=who;x.leader=p.leader;x.declarer=p.declarer;x.trump=no_trump;x.misere=true;
            x.own=p.hand[who];x.unseen=public_deck&~x.own;x.table=p.table;x.forbidden=forbidden;
            for(int i=0;i<seats;++i)x.remaining[i]=std::popcount(p.hand[i]);
            c=choose(x,who==tested?samples:opponent_samples,s,who==tested?policy:Vote,taken);
        }
        if(!p.table.empty()&&c/ranks!=p.table[0]/ranks)forbidden[who]|=Mask{255}<<((p.table[0]/ranks)*ranks);
        public_deck&=~bit(c);auto [q,g]=play(p,c);p=std::move(q);taken+=g;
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
struct Options {unsigned deals=10,samples=8,opponents=8,cards=6;std::uint64_t seed=202611301;std::string csv;};
template<class T>T num(std::string_view s){T x{};auto [p,e]=std::from_chars(s.data(),s.data()+s.size(),x);if(e!=std::errc{}||p!=s.data()+s.size())throw std::invalid_argument("invalid unsigned integer");return x;}
constexpr auto help=R"(Preferans Lab — dedicated misere study
Usage: preferans-misere [OPTIONS]
  -d, --deals N      Independent synthetic deals (default 10)
  -n, --samples N    Tested player's samples per decision (default 8)
  -o, --opponents N  Fixed voting opponent sample count (default 8)
  -c, --cards N      Cards per player, 1–10 (default 6)
  -s, --seed N       Reproducible unsigned 64-bit seed (default 202611301)
      --csv PATH     Optional per-deal outcomes CSV
  -h, --help         Show help
Policies: voting, expected tricks, probability of zero tricks with mean-trick
 tie-break and mean-trick fallback after failure. Three tested seats per deal.
Positive paired deltas always favor tested policy; zero_rate is declarer success.
Defender results are averaged within each deal before estimating uncertainty.
)";
}
int main(int argc,char** argv){try{
    Options o;std::array<bool,6> seen{};
    for(int i=1;i<argc;++i){std::string_view k=argv[i];if(k=="-h"||k=="--help"){std::cout<<help;return 0;}
        int id=k=="-d"||k=="--deals"?0:k=="-n"||k=="--samples"?1:k=="-o"||k=="--opponents"?2:k=="-c"||k=="--cards"?3:k=="-s"||k=="--seed"?4:k=="--csv"?5:-1;
        if(id<0||seen[id]||i+1==argc)throw std::invalid_argument("unknown, duplicate or missing option value");seen[id]=true;std::string_view v=argv[++i];
        switch(id){case 0:o.deals=num<unsigned>(v);break;case 1:o.samples=num<unsigned>(v);break;case 2:o.opponents=num<unsigned>(v);break;case 3:o.cards=num<unsigned>(v);break;case 4:o.seed=num<std::uint64_t>(v);break;case 5:o.csv=v;break;}}
    if(!o.deals||!o.samples||!o.opponents||o.cards<1||o.cards>10)throw std::invalid_argument("invalid configuration");
    std::ofstream csv;if(!o.csv.empty()){csv.open(o.csv);if(!csv)throw std::runtime_error("cannot open CSV");csv<<"deal,dd_zero,leader,declarer";for(int seat=0;seat<seats;++seat)for(auto n:names)csv<<",seat"<<seat<<'_'<<n;csv<<",hand0,hand1,hand2"<<'\n';}
    std::mt19937_64 rng(o.seed);std::array<int,deck> ids;std::iota(ids.begin(),ids.end(),0);
    // All deals, DD-zero-feasible deals, DD-zero-impossible deals; declarer/defender roles.
    Stats st[3][2][Policies];std::uint64_t feasible=0;
    for(unsigned d=0;d<o.deals;++d){std::shuffle(ids.begin(),ids.end(),rng);Position p;p.misere=true;p.trump=no_trump;p.leader=d%seats;p.declarer=(d/seats)%seats;
        for(unsigned i=0;i<o.cards*seats;++i)p.hand[i%seats]|=bit(ids[i]);
        bool possible=optimized(p)==0;feasible+=possible;int out[seats][Policies]{};
        for(int seat=0;seat<seats;++seat){auto seed=rng();for(int k=0;k<Policies;++k)out[seat][k]=run(p,seat,Policy(k),o.samples,o.opponents,seed);}
        if(csv.is_open()){csv<<d<<','<<possible<<','<<p.leader<<','<<p.declarer;for(auto& row:out)for(int t:row)csv<<','<<t;for(auto h:p.hand)csv<<','<<h;csv<<'\n';}
        for(int role=0;role<2;++role){double t[Policies]{},z[Policies]{};for(int seat=0;seat<seats;++seat)if((seat!=p.declarer)==bool(role))for(int k=0;k<Policies;++k){t[k]+=out[seat][k];z[k]+=out[seat][k]==0;}
            for(int k=0;k<Policies;++k){t[k]/=role?2:1;z[k]/=role?2:1;}
            for(int k=0;k<Policies;++k)for(int g:{0,possible?1:2})st[g][role][k].add(t[k],z[k],t[Vote],z[Vote],t[Mean],z[Mean],role);}
    }
    if(csv.is_open()){csv.flush();if(!csv)throw std::runtime_error("CSV write failed");}
    std::cout<<std::setprecision(12)<<"{\"deals\":"<<o.deals<<",\"cards\":"<<o.cards<<",\"samples\":"<<o.samples<<",\"opponent_samples\":"<<o.opponents<<",\"seed\":"<<o.seed<<",\"dd_zero_deals\":"<<feasible<<",\"groups\":{";
    const char* groups[]={"all","dd_zero_possible","dd_zero_impossible"};const char* roles[]={"declarer","defender"};
    for(int g=0;g<3;++g){if(g)std::cout<<',';std::cout<<'"'<<groups[g]<<"\":{";for(int r=0;r<2;++r){if(r)std::cout<<',';std::cout<<'"'<<roles[r]<<"\":{";for(int k=0;k<Policies;++k){if(k)std::cout<<',';std::cout<<'"'<<names[k]<<"\":";st[g][r][k].print(std::cout);}std::cout<<'}';}std::cout<<'}';}std::cout<<"}}\n";return 0;
}catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<"\nUse -h for help.\n";return 1;}}
