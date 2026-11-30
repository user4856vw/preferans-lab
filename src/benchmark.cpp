#include "benchmark.hpp"
#include "process_workers.hpp"
#include "engine.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <sstream>
#include <stdexcept>
namespace pref {
namespace {
// All seats see only own cards and public information. Opponents use voting.
int run(Position p,int tested,bool utility,unsigned samples,std::uint64_t seed){
    // Full initial hands have two unknown discards; synthetic short endgames
    // have a public card universe by construction.
    Mask public_deck=std::popcount(p.hand[0])==10 ? ~Mask{0} : (p.hand[0]|p.hand[1]|p.hand[2]);
    std::array<Mask,seats> forbidden{};
    int tricks=0;std::mt19937_64 seeds(seed);
    while(p.hand[0]||p.hand[1]||p.hand[2]){
        int who=p.next();InformationSet x;
        x.observer=who;x.leader=p.leader;x.declarer=p.declarer;x.trump=p.trump;x.misere=p.misere;x.own=p.hand[who];x.unseen=public_deck&~x.own;x.table=p.table;x.forbidden=forbidden;
        for(int i=0;i<seats;++i)x.remaining[i]=std::popcount(p.hand[i]);
        // public_deck contains unplayed cards and, for full hands, the unknown discards.
        auto decision_seed=seeds();
        Mask legal_moves=legal(p);
        // A forced move cannot depend on the sampled deals. Consume the same seed.
        int c;
        if(std::has_single_bit(legal_moves)) c=std::countr_zero(legal_moves);
        else {
        auto moves=compare(x,samples,decision_seed);
        bool maximize=(who==p.declarer)!=p.misere;
        auto merit=[&](Estimate m){return who==tested&&utility?(maximize?m.mean_tricks:-m.mean_tricks):double(m.votes);};
        auto best=moves.front();for(auto m:moves)if(merit(m)>merit(best))best=m;
        c=best.card;
        }
        if(!p.table.empty()&&c/ranks!=p.table[0]/ranks){forbidden[who]|=Mask{255}<<((p.table[0]/ranks)*ranks);if(p.trump!=no_trump&&c/ranks!=p.trump)forbidden[who]|=Mask{255}<<(p.trump*ranks);}
        public_deck&=~bit(c);auto [q,g]=play(p,c);p=std::move(q);tricks+=g;
    }
    return ((tested==p.declarer)!=p.misere)?tricks:-tricks;
}
}
std::string benchmark(unsigned deals,unsigned samples,unsigned cards,std::uint64_t seed,int trump,bool misere,unsigned workers){
    if(!deals||!samples||cards<1||cards>10||trump<0||trump>no_trump||(misere&&trump!=no_trump))throw std::invalid_argument("invalid benchmark configuration");
    std::mt19937_64 rng(seed);std::array<int,deck> ids;std::iota(ids.begin(),ids.end(),0);
    struct Task {std::array<Mask,seats> hands{};std::array<std::uint64_t,seats> seeds{};};
    using Result=std::array<int,seats>;
    // Prepare original serial random stream before forking. No worker RNG
    // determines deal identity or paired seeds.
    std::vector<Task> tasks(deals);
    for(auto& task:tasks){
        std::shuffle(ids.begin(),ids.end(),rng);
        for(unsigned i=0;i<cards*seats;++i)task.hands[i%seats]|=bit(ids[i]);
        for(auto& s:task.seeds)s=rng();
    }
    unsigned actual=resolve_workers(workers,deals);
    if(workers!=1)std::fprintf(stderr,"workers: %u (auto capacity %u)\n",actual,available_workers());
    auto results=process_deals<Result>(deals,actual,[&](unsigned d){
        const auto& task=tasks[d];Position p;p.hand=task.hands;p.trump=trump;p.misere=misere;p.leader=d%seats;p.declarer=(d/seats)%seats;
        Result out{};
        for(int seat=0;seat<seats;++seat){auto s=task.seeds[seat];int a=run(p,seat,false,samples,s),b=run(p,seat,true,samples,s);out[seat]=b-a;}
        return out;
    });
    double sum=0,squares=0;int wins=0,ties=0,losses=0;
    for(const auto& out:results){
        double deal_delta=0;
        for(int delta:out){deal_delta+=delta;wins+=delta>0;ties+=delta==0;losses+=delta<0;}
        deal_delta/=seats;sum+=deal_delta;squares+=deal_delta*deal_delta;
    }
    double mean=sum/deals;std::ostringstream o;o<<std::fixed<<std::setprecision(5);
    o<<"{\"deals\":"<<deals<<",\"paired_seat_runs\":"<<std::uint64_t(deals)*seats<<",\"samples_per_move\":"<<samples<<",\"cards_per_hand\":"<<cards<<",\"seed\":"<<seed<<",\"trump\":"<<trump<<",\"misere\":"<<(misere?"true":"false")<<",\"mean_signed_trick_delta\":"<<mean<<",\"cluster_standard_error\":";
    if(deals>1)o<<std::sqrt(std::max(0.0,(squares-sum*sum/deals)/(deals-1)/deals));else o<<"null";
    o<<",\"wins\":"<<wins<<",\"ties\":"<<ties<<",\"losses\":"<<losses<<"}";return o.str();
}
}
