#include "training.hpp"
#include <algorithm>
#include <bit>
#include <numeric>
#include <map>
#include <stdexcept>
namespace pref {
Position training_deal(std::uint64_t seed,int cards,int trump,bool misere){
    if(cards<1||cards>10)throw std::invalid_argument("cards must be 1–10");
    std::array<int,deck> ids;std::iota(ids.begin(),ids.end(),0);
    std::mt19937_64 rng(seed);std::shuffle(ids.begin(),ids.end(),rng);
    Position p;p.trump=trump;p.misere=misere;
    for(int i=0;i<cards*seats;++i)p.hand[i%seats]|=bit(ids[i]);
    validate(p);return p;
}
Replay replay(Position initial,const std::vector<int>& path){
    validate(initial);Replay r{initial,0};
    for(int c:path){auto [next,g]=play(r.position,c);r.position=std::move(next);r.taken+=g;}
    return r;
}
Mask training_known_dead(const Position& initial,int actor){
    if(actor<0||actor>=seats)throw std::invalid_argument("invalid actor");
    // Synthetic short deals publish all out-of-play cards. In a full
    // post-discard deal, only the declarer knows the two discards.
    if(std::popcount(initial.hand[0])==10 && actor!=initial.declarer)return 0;
    return ~(initial.hand[0]|initial.hand[1]|initial.hand[2]);
}
InformationSet training_information(const Position& initial,const std::vector<int>& path,int actor){
    validate(initial);
    Mask available=~training_known_dead(initial,actor);
    Position p=initial;std::array<Mask,seats> forbidden{};
    for(int c:path){
        int who=p.next();
        auto [q,g]=play(p,c);
        if(!p.table.empty()&&c/ranks!=p.table[0]/ranks){
            forbidden[who]|=Mask{255}<<((p.table[0]/ranks)*ranks);
            if(p.trump!=no_trump&&c/ranks!=p.trump)forbidden[who]|=Mask{255}<<(p.trump*ranks);
        }
        available&=~bit(c);p=std::move(q);
    }
    if(actor!=p.next())throw std::invalid_argument("actor is not next to play");
    InformationSet x;
    x.observer=actor;x.leader=p.leader;x.declarer=p.declarer;x.trump=p.trump;x.misere=p.misere;
    x.own=p.hand[actor];x.unseen=available&~x.own;x.table=p.table;x.forbidden=forbidden;
    for(int i=0;i<seats;++i)x.remaining[i]=std::popcount(p.hand[i]);
    return x;
}
std::vector<TrainingEstimate> training_estimates(const InformationSet& x,unsigned n,std::uint64_t seed,int taken){
    if(n==0||x.observer!=(x.leader+int(x.table.size()))%seats)throw std::invalid_argument("invalid training evaluation");
    std::mt19937_64 rng(seed);
    std::vector<TrainingEstimate> result;
    // Each distinct sampled world is solved once. Repeated draws still count
    // with their original multiplicity; RNG and estimator remain unchanged.
    std::map<std::array<Mask,seats>,std::vector<Move>> worlds;
    for(unsigned i=0;i<n;++i){
        auto p=sample(x,rng);
        auto it=worlds.find(p.hand);
        if(it==worlds.end())it=worlds.emplace(p.hand,evaluate(p)).first;
        const auto& moves=it->second;
        if(moves.empty())throw std::invalid_argument("finished position");
        if(i==0)for(auto m:moves)result.push_back({m.card,0,0,0});
        bool maximize=(x.observer==x.declarer)!=x.misere;
        int best=maximize?-1:11;
        for(auto m:moves)best=maximize?std::max(best,m.tricks):std::min(best,m.tricks);
        if(moves.size()!=result.size())throw std::logic_error("inconsistent legal set");
        for(unsigned j=0;j<moves.size();++j){
            auto m=moves[j];auto& r=result[j];
            if(m.card!=r.card)throw std::logic_error("inconsistent card ordering");
            r.mean+=taken+m.tricks;r.votes+=m.tricks==best;r.zero+=taken+m.tricks==0;
        }
    }
    for(auto& r:result)r.mean/=n;
    return result;
}
int select_move(const InformationSet& x,const std::vector<TrainingEstimate>& a,DecisionPolicy policy,int taken){
    if(a.empty())throw std::invalid_argument("no legal move");
    bool maximize=(x.observer==x.declarer)!=x.misere;
    auto better=[&](const TrainingEstimate& l,const TrainingEstimate& r){
        if(policy==DecisionPolicy::Vote)return l.votes>r.votes;
        if(policy==DecisionPolicy::Zero && x.misere && taken==0 && l.zero!=r.zero)
            return maximize?l.zero<r.zero:l.zero>r.zero;
        return maximize?l.mean>r.mean:l.mean<r.mean;
    };
    auto best=a.front();for(auto v:a)if(better(v,best))best=v;return best.card;
}
int training_bot(const InformationSet& x,unsigned n,std::uint64_t seed,int taken,DecisionPolicy policy){
    return select_move(x,training_estimates(x,n,seed,taken),policy,taken);
}
}
