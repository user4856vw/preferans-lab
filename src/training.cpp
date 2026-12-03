#include "training.hpp"
#include <algorithm>
#include <bit>
#include <numeric>
#include <map>
#include <cmath>
#include <limits>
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
// The caller owns the prepared support; the fallback must not build it again.
static std::vector<TrainingEstimate> sampled_estimates(const InformationSet& x,const PreparedSampler& sampler,unsigned n,std::uint64_t seed,int taken){
    std::mt19937_64 rng(seed);
    std::vector<TrainingEstimate> result;
    // Each distinct sampled world is solved once. Repeated draws still count
    // with their original multiplicity; RNG and estimator remain unchanged.
    std::map<std::array<Mask,seats>,std::vector<Move>> worlds;
    if(sampler.world_count()==1){
        auto p=sampler.at(0);auto moves=evaluate(p);if(moves.empty())throw std::invalid_argument("finished position");
        bool max=(x.observer==x.declarer)!=x.misere;int best=max?-1:11;
        for(auto m:moves)best=max?std::max(best,m.tricks):std::min(best,m.tricks);
        for(auto m:moves){int total=taken+m.tricks;if(total<0||total>10)throw std::invalid_argument("invalid trick count");TrainingEstimate r{m.card,double(total),m.tricks==best?n:0u,total==0?n:0u};r.histogram[total]=n;result.push_back(r);}
        return result;
    }
    for(unsigned i=0;i<n;++i){
        auto p=sampler.draw(rng);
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
            if(taken+m.tricks<0||taken+m.tricks>10)throw std::invalid_argument("invalid trick count");
            r.mean+=taken+m.tricks;r.votes+=m.tricks==best;r.zero+=taken+m.tricks==0;++r.histogram[taken+m.tricks];
        }
    }
    for(auto& r:result)r.mean/=n;
    return result;
}
std::vector<TrainingEstimate> training_estimates(const InformationSet& x,unsigned n,std::uint64_t seed,int taken){
    if(n==0||x.observer!=(x.leader+int(x.table.size()))%seats)throw std::invalid_argument("invalid training evaluation");
    PreparedSampler sampler(x);
    return sampled_estimates(x,sampler,n,seed,taken);
}
WorldEstimate world_estimates(const InformationSet& x,unsigned budget,std::uint64_t seed,int taken,bool enumerate_small){
    if(!budget||x.observer!=(x.leader+int(x.table.size()))%seats)throw std::invalid_argument("invalid world evaluation");
    PreparedSampler sampler(x);
    if(!enumerate_small||sampler.world_count()>budget)return {sampled_estimates(x,sampler,budget,seed,taken),budget,sampler.world_count()==1};
    unsigned n=static_cast<unsigned>(sampler.world_count());WorldEstimate out;out.worlds=n;out.exact=true;
    for(unsigned i=0;i<n;++i){
        auto moves=evaluate(sampler.at(i));if(moves.empty())throw std::invalid_argument("finished position");
        bool max=(x.observer==x.declarer)!=x.misere;int best=max?-1:11;
        for(auto m:moves)best=max?std::max(best,m.tricks):std::min(best,m.tricks);
        if(i==0)for(auto m:moves)out.estimates.push_back({m.card,0,0,0});
        for(unsigned j=0;j<moves.size();++j){auto m=moves[j];auto& r=out.estimates[j];int total=taken+m.tricks;
            if(total<0||total>10||r.card!=m.card)throw std::logic_error("invalid exact result");
            r.mean+=total;r.votes+=m.tricks==best;r.zero+=total==0;++r.histogram[total];}
    }
    for(auto& r:out.estimates)r.mean/=n;
    return out;
}
int select_move(const InformationSet& x,const std::vector<TrainingEstimate>& a,DecisionPolicy policy,int taken){
    if(a.empty())throw std::invalid_argument("no legal move");
    bool maximize=(x.observer==x.declarer)!=x.misere;
    auto better=[&](const TrainingEstimate& l,const TrainingEstimate& r){
        if(policy==DecisionPolicy::Vote)return l.votes>r.votes;
        if(x.misere&&(policy==DecisionPolicy::ScoreSochi||policy==DecisionPolicy::ScoreLeningrad)){
            auto score=[&](const TrainingEstimate& v){std::int64_t tricks=0;for(int k=1;k<=10;++k)tricks+=std::int64_t(k)*v.histogram[k];return std::int64_t(v.zero)-(policy==DecisionPolicy::ScoreLeningrad?2:1)*tricks;};
            auto a=score(l),b=score(r);if(a!=b)return x.observer==x.declarer?a>b:a<b;
        }
        if(policy==DecisionPolicy::Zero && x.misere && taken==0 && l.zero!=r.zero)
            return maximize?l.zero<r.zero:l.zero>r.zero;
        return maximize?l.mean>r.mean:l.mean<r.mean;
    };
    auto best=a.front();for(auto v:a)if(better(v,best))best=v;return best.card;
}
int training_bot(const InformationSet& x,unsigned n,std::uint64_t seed,int taken,DecisionPolicy policy){
    return select_move(x,training_estimates(x,n,seed,taken),policy,taken);
}
AdaptiveResult adaptive_estimates(const InformationSet& x,unsigned minimum,unsigned maximum,double alpha,std::uint64_t seed,int taken,DecisionPolicy policy){
    if(policy==DecisionPolicy::ScoreSochi||policy==DecisionPolicy::ScoreLeningrad)throw std::invalid_argument("adaptive score policy not implemented");
    if(!minimum||minimum>maximum||maximum>10000||!std::isfinite(alpha)||alpha<=0||alpha>=1||x.observer!=(x.leader+int(x.table.size()))%seats)
        throw std::invalid_argument("invalid adaptive configuration");
    // Finite deterministic checkpoints: double the sample count, then cap.
    std::vector<unsigned> looks;
    for(unsigned n=minimum;;n=std::min(maximum,n*2)){looks.push_back(n);if(n==maximum)break;}
    PreparedSampler sampler(x);std::mt19937_64 rng(seed);
    std::map<std::array<Mask,seats>,std::vector<Move>> worlds;
    AdaptiveResult result;std::vector<double> utility_sum;
    const auto classes=equivalent_moves(x);
    std::vector<unsigned> representatives;
    bool maximize=(x.observer==x.declarer)!=x.misere;
    // The primary objective is bounded in [0,1]. For mean tricks use
    // the number of uncompleted tricks as range; constant taken cancels.
    int remaining=(x.remaining[0]+x.remaining[1]+x.remaining[2]+int(x.table.size()))/3;
    if(remaining<=0)throw std::invalid_argument("finished decision");
    unsigned next_look=0;
    for(unsigned i=1;i<=maximum;++i){
        auto p=sampler.draw(rng);
        auto it=worlds.find(p.hand);
        if(it==worlds.end())it=worlds.emplace(p.hand,evaluate(p)).first;
        const auto& moves=it->second;
        if(moves.empty())throw std::invalid_argument("finished decision");
        if(i==1){
            for(auto m:moves)result.estimates.push_back({m.card,0,0,0});
            utility_sum.resize(moves.size());
            for(Mask group:classes){
                int card=std::countr_zero(group);
                auto it=std::find_if(moves.begin(),moves.end(),[&](Move m){return m.card==card;});
                if(it==moves.end())throw std::logic_error("missing equivalence representative");
                representatives.push_back(unsigned(it-moves.begin()));
            }
            if(representatives.empty())throw std::logic_error("empty equivalence partition");
        }
        int best=maximize?-1:11;
        for(auto m:moves)best=maximize?std::max(best,m.tricks):std::min(best,m.tricks);
        for(unsigned j=0;j<moves.size();++j){
            auto m=moves[j];auto& r=result.estimates[j];
            if(m.card!=r.card)throw std::logic_error("inconsistent legal set");
            bool vote=m.tricks==best,zero=taken+m.tricks==0;
            r.mean+=taken+m.tricks;r.votes+=vote;r.zero+=zero;++r.histogram.at(taken+m.tricks);
            if(policy==DecisionPolicy::Vote)utility_sum[j]+=vote;
            else if(policy==DecisionPolicy::Zero&&x.misere&&taken==0)utility_sum[j]+=maximize?!zero:zero;
            else utility_sum[j]+=maximize?double(m.tricks)/remaining:1.-double(m.tricks)/remaining;
        }
        if(i!=looks[next_look])continue;
        ++next_look;result.samples=i;
        unsigned k=representatives.size();
        // One-sided Hoeffding for paired differences in [-1,1].
        // Union bound over all ordered card pairs and prespecified looks:
        // protects selection of the empirical leader and optional stopping.
        double margin=k>1?std::sqrt(2.*std::log(double(k)*(k-1)*looks.size()/alpha)/i):0.;
        auto lead=*std::max_element(representatives.begin(),representatives.end(),
            [&](unsigned a,unsigned b){return utility_sum[a]<utility_sum[b];});
        bool separated=true;
        for(unsigned j:representatives)if(j!=lead&&(utility_sum[lead]-utility_sum[j])/i<=margin)separated=false;
        if(separated||i==maximum){
            result.certified=separated;
            for(auto& r:result.estimates)r.mean/=i;
            result.card=select_move(x,result.estimates,policy,taken);
            return result;
        }
    }
    throw std::logic_error("unreachable adaptive loop");
}
}
