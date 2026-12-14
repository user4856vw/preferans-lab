#pragma once
#include "training.hpp"
#include <optional>
#include <span>
#include <string_view>

namespace pref {
struct ExperimentPolicy {
    std::string_view id, label, description;
    DecisionPolicy policy;
};
std::span<const ExperimentPolicy> experiment_policies();
const ExperimentPolicy& experiment_policy(std::string_view id);
int experiment_choice(const ExperimentPolicy&, const InformationSet&, const std::vector<TrainingEstimate>&);

enum class ExperimentSampling { Uniform, LegacyReplacement };
ExperimentSampling experiment_sampling(std::string_view id);
std::string_view sampling_id(ExperimentSampling);
std::uint64_t bounded_random(std::mt19937_64&, std::uint64_t bound);
std::vector<std::uint64_t> experiment_ranks(std::uint64_t support, unsigned budget, std::uint64_t seed,
                                           const std::function<void()>& check = {});
InformationSet experiment_observation(const Position&, Mask public_remaining, const std::array<Mask, seats>& exclusions);

struct ExperimentEstimate {
    std::uint64_t support = 0;
    unsigned unique = 0, denominator = 0;
    std::string_view method;
    std::vector<TrainingEstimate> moves;
};
ExperimentEstimate experiment_estimate(const InformationSet&, int taken, unsigned budget,
                                       std::uint64_t seed, ExperimentSampling,
                                       const std::function<void()>& check = {});

struct ExperimentConfig {
    unsigned deals, budget, cards;
    std::uint64_t seed;
    int trump;
    bool misere;
    ExperimentSampling sampling;
    std::string_view reference, candidate, opponents;
    std::optional<std::uint64_t> analysis_root = std::nullopt;
};
struct ExperimentTask {
    Position position;
    std::array<std::uint64_t, seats> analysis;
};
using SeatDeltas = std::array<int, seats>;
std::vector<ExperimentTask> experiment_tasks(const ExperimentConfig&, const std::function<void()>& check = {});
std::uint64_t experiment_analysis_seed(std::uint64_t deal_seed);
std::string experiment_deal(const ExperimentConfig&, const ExperimentTask&, unsigned index,
                            const std::function<void()>& check = {});
SeatDeltas experiment_deltas(const ExperimentConfig&, const ExperimentTask&);
int experiment_signed_tricks(const Position&, int tested_seat, int declarer_tricks);

// Indexed synthetic deals and an independently keyed analysis stream permit
// deterministic restart at a deal boundary without replaying earlier deals.
struct BatchStop { std::string_view reason; };
std::string batch_deal(const ExperimentConfig&, unsigned index, const std::function<void()>& check = {});
std::string batch_decision(const InformationSet&, int taken, unsigned budget, std::uint64_t analysis_seed,
                           const ExperimentPolicy&, const std::function<void()>& check = {});

struct ExperimentSummary {
    unsigned deals = 0, wins = 0, ties = 0, losses = 0;
    double mean = 0;
    std::optional<double> standard_error;
};
ExperimentSummary experiment_summary(std::span<const SeatDeltas>);
}
