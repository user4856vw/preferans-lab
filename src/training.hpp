#pragma once
#include "engine.hpp"
#include <functional>
namespace pref {
struct Replay { Position position; int taken=0; };
Position training_deal(std::uint64_t seed,int cards,int trump,bool misere);
Replay replay(Position initial,const std::vector<int>& path);
// Only the actor's own hand and legitimate public information cross this boundary.
InformationSet training_information(const Position& initial,const std::vector<int>& path,int actor);
Mask training_known_dead(const Position& initial,int actor);
struct TrainingEstimate {int card; double mean; unsigned votes; unsigned zero; std::array<unsigned,11> histogram{};};
std::vector<TrainingEstimate> training_estimates(const InformationSet&,unsigned samples,std::uint64_t seed,int taken,
    const std::function<void()>& check={});
enum class DecisionPolicy { Vote, Mean, Zero, ScoreSochi, ScoreLeningrad, VoteThenMean };
// Exact enumeration only if support fits budget; result counts use actual denominator.
struct WorldEstimate {std::vector<TrainingEstimate> estimates;unsigned worlds=0;bool exact=false;};
WorldEstimate world_estimates(const InformationSet&,unsigned budget,std::uint64_t seed,int taken,bool enumerate_small);
int select_move(const InformationSet&,const std::vector<TrainingEstimate>&,DecisionPolicy,int taken);
// Opt-in finite-look paired confidence rule. Fixed-budget API unchanged.
struct AdaptiveResult {std::vector<TrainingEstimate> estimates;unsigned samples=0;bool certified=false;int card=-1;};
AdaptiveResult adaptive_estimates(const InformationSet&,unsigned minimum,unsigned maximum,double alpha,std::uint64_t seed,int taken,DecisionPolicy);
int training_bot(const InformationSet&,unsigned samples,std::uint64_t seed,int taken,DecisionPolicy policy=DecisionPolicy::Vote);
}
