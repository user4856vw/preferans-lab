#pragma once
#include "competitive.hpp"

namespace pref {
// All seats are absolute. Rotation for the viewer happens after calculation.
struct TrainingPosition {
    Position position;
    std::array<int, seats> tricks{};
    std::array<Mask, seats> voids{};
    Mask played=0, public_out=0, discard=0;
    int first=0, mode=4, convention=0, level=6, whist_mask=-1;
    std::vector<int> talon, recorded_prefix;
    bool unknown_synthetic_discard=false;
};

struct TrainingFrame {
    Position position;
    std::array<int, seats> tricks{};
    std::array<Mask, seats> voids{};
    Mask played=0;
    std::vector<int> last;
    int last_leader=-1, last_winner=-1;
};

TrainingPosition random_training_position(std::uint64_t seed,int cards,int mode,int first,int declarer,int convention,int level);
TrainingFrame training_frame(const TrainingPosition&,const std::vector<int>& continuation);
Mask training_legal(const TrainingPosition&,const TrainingFrame&);
Mask training_visible_out(const TrainingPosition&,const TrainingFrame&,int observer);
InformationSet training_projection(const TrainingPosition&,const TrainingFrame&);
}
