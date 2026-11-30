#pragma once
#include "engine.hpp"
namespace pref {
struct Replay { Position position; int taken=0; };
Position training_deal(std::uint64_t seed,int cards,int trump,bool misere);
Replay replay(Position initial,const std::vector<int>& path);
// Only the actor's own hand and legitimate public information cross this boundary.
InformationSet training_information(const Position& initial,const std::vector<int>& path,int actor);
Mask training_known_dead(const Position& initial,int actor);
struct TrainingEstimate {int card; double mean; unsigned votes; unsigned zero;};
std::vector<TrainingEstimate> training_estimates(const InformationSet&,unsigned samples,std::uint64_t seed,int taken);
enum class DecisionPolicy { Vote, Mean, Zero };
int select_move(const InformationSet&,const std::vector<TrainingEstimate>&,DecisionPolicy,int taken);
int training_bot(const InformationSet&,unsigned samples,std::uint64_t seed,int taken,DecisionPolicy policy=DecisionPolicy::Vote);
}
