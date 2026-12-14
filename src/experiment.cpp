#include "experiment.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iomanip>
#include <locale>
#include <map>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace pref {
namespace {
constexpr std::array policies{
    ExperimentPolicy{"voting@1", "Голосование", "Выбирает ход с наибольшим числом голосов за оптимальность.", DecisionPolicy::Vote},
    ExperimentPolicy{"expected-tricks@1", "Ожидаемые взятки", "Максимизирует или минимизирует среднее число взяток разыгрывающего по роли и контракту.", DecisionPolicy::Mean}
};
constexpr std::string_view uniform_id = "uniform-distinct@1", legacy_id = "legacy-replacement@1";

bool valid_game(int trump, bool misere) {
    return trump >= 0 && trump <= no_trump && (!misere || trump == no_trump);
}

Mask suit_of(int card) { return Mask{255} << (card / ranks * ranks); }

Mask actor_legal(const InformationSet& x) {
    if (x.observer < 0 || x.observer >= seats || x.observer != (x.leader + int(x.table.size())) % seats ||
        !valid_game(x.trump, x.misere)) throw std::invalid_argument("invalid experiment information");
    if (x.table.empty()) return x.own;
    if (Mask follow = x.own & suit_of(x.table.front())) return follow;
    if (x.trump != no_trump) if (Mask trumps = x.own & (Mask{255} << (x.trump * ranks))) return trumps;
    return x.own;
}

void add_world(ExperimentEstimate& result, const std::vector<Move>& moves, Mask legal, bool maximize, int taken) {
    if (moves.size() != unsigned(std::popcount(legal))) throw std::logic_error("sample changes legal moves");
    int best = maximize ? -1 : 11;
    for (auto move : moves) best = maximize ? std::max(best, move.tricks) : std::min(best, move.tricks);
    if (result.moves.empty()) for (auto move : moves) result.moves.push_back({move.card, 0, 0, 0});
    for (std::size_t i = 0; i < moves.size(); ++i) {
        auto move = moves[i];
        auto& estimate = result.moves[i];
        int tricks = taken + move.tricks;
        if (estimate.card != move.card || !(legal & bit(move.card)) || tricks < 0 || tricks > 10)
            throw std::logic_error("invalid sampled evaluation");
        estimate.mean += tricks;
        estimate.votes += move.tricks == best;
        estimate.zero += tricks == 0;
        ++estimate.histogram[tricks];
    }
    ++result.denominator;
}

template<class Values> void write_array(std::ostream& out, const Values& values) {
    out << '[';
    bool first = true;
    for (auto value : values) {
        if (!first) out << ',';
        out << value;
        first = false;
    }
    out << ']';
}

struct BatchTrace {
    int taken = 0;
    std::vector<int> path;
    std::vector<std::string> steps;
};

void write_batch_decision(std::ostream& out, const InformationSet& view, int taken, std::uint64_t key,
                          const ExperimentPolicy& policy, const ExperimentEstimate& result) {
    const auto legal = actor_legal(view);
    const auto pick = [&](const ExperimentPolicy& p) {
        return result.moves.empty() ? std::countr_zero(legal) : experiment_choice(p, view, result.moves);
    };
    out << "{\"actor\":" << view.observer << ",\"leader\":" << view.leader
        << ",\"own\":" << view.own << ",\"unseen\":" << view.unseen << ",\"legal\":" << legal
        << ",\"taken\":" << taken << ",\"remaining\":";
    write_array(out, view.remaining);
    out << ",\"excluded\":";
    write_array(out, view.forbidden);
    out << ",\"table\":";
    write_array(out, view.table);
    out << ",\"analysisSeed\":\"" << key << "\",\"policy\":\"" << policy.id
        << "\",\"selected\":" << pick(policy)
        << ",\"voting\":" << pick(experiment_policy("voting@1"))
        << ",\"expected\":" << pick(experiment_policy("expected-tricks@1"))
        << ",\"method\":\"" << result.method << "\",\"support\":" << result.support
        << ",\"denominator\":" << result.denominator << ",\"moves\":[";
    bool first = true;
    for (const auto& estimate : result.moves) {
        if (!first) out << ',';
        first = false;
        out << '[' << estimate.card << ',' << std::lround(estimate.mean * result.denominator)
            << ',' << estimate.votes << ',' << estimate.zero << ',';
        write_array(out, estimate.histogram);
        out << ']';
    }
    out << "]}";
}

void write_json_text(std::ostream& out, std::string_view value) {
    out << '"';
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') out << '\\' << static_cast<char>(c);
        else if (c >= 32 && c < 127) out << static_cast<char>(c);
        else out << '?';
    }
    out << '"';
}

struct Arm {
    int taken = 0;
    std::vector<int> path;
    std::string decisions;
};

Arm run_arm(Position position, int tested, const ExperimentPolicy& tested_policy, const ExperimentPolicy& opponent,
            unsigned cards, unsigned budget, ExperimentSampling sampling, std::uint64_t seed, bool record,
            const std::function<void()>& check, BatchTrace* trace = nullptr) {
    // Both protocols are synthetic post-discard exercises. The unused cards of a
    // short deal are public. The two unused full-deal cards are unknown to all seats.
    Mask remaining_public = cards == 10 ? ~Mask{0} : position.hand[0] | position.hand[1] | position.hand[2];
    std::array<Mask, seats> excluded{};
    std::mt19937_64 seeds(seed);
    Arm arm;
    std::ostringstream log;
    log.imbue(std::locale::classic());
    while (position.hand[0] || position.hand[1] || position.hand[2]) {
        if (check) check();
        auto info = experiment_observation(position, remaining_public, excluded);
        int actor = info.observer;
        auto decision_seed = seeds(); // Every action consumes one key, including forced moves.
        const auto& policy = actor == tested ? tested_policy : opponent;
        Mask legal_moves = actor_legal(info);
        if (!legal_moves) throw std::logic_error("no legal experiment action");
        int card = std::countr_zero(legal_moves);
        std::string batch_step;
        if (!record && sampling == ExperimentSampling::LegacyReplacement && !std::has_single_bit(legal_moves)) {
            std::vector<TrainingEstimate> moves;
            for (auto move : compare(info, budget, decision_seed))
                moves.push_back({move.card, move.mean_tricks, static_cast<unsigned>(move.votes), 0});
            card = experiment_choice(policy, info, moves);
        } else if (record || !std::has_single_bit(legal_moves)) {
            auto evaluation = experiment_estimate(info, arm.taken, budget, decision_seed, sampling, check);
            if (!evaluation.moves.empty()) card = experiment_choice(policy, info, evaluation.moves);
            if (trace) {
                std::ostringstream step;
                step.imbue(std::locale::classic());
                write_batch_decision(step, info, arm.taken, decision_seed, policy, evaluation);
                batch_step = step.str();
            } else if (record) {
                if (!arm.path.empty()) log << ',';
                log << "{\"actor\":" << actor << ",\"policy\":\"" << policy.id << "\",\"analysisSeed\":\"" << decision_seed
                    << "\",\"method\":\"" << evaluation.method << "\",\"support\":" << evaluation.support
                    << ",\"unique\":" << evaluation.unique << ",\"duplicates\":" << evaluation.denominator - evaluation.unique
                    << ",\"denominator\":" << evaluation.denominator << ",\"moves\":[";
                bool first = true;
                for (auto m : evaluation.moves) {
                    if (!first) log << ',';
                    log << '[' << m.card << ',' << std::lround(m.mean * evaluation.denominator) << ','
                        << m.votes << ',' << m.zero << ']';
                    first = false;
                }
                log << "]}";
            }
        }
        if (record) arm.path.push_back(card);
        if (!position.table.empty() && card / ranks != position.table.front() / ranks) {
            excluded[actor] |= suit_of(position.table.front());
            if (position.trump != no_trump && card / ranks != position.trump)
                excluded[actor] |= Mask{255} << (position.trump * ranks);
        }
        remaining_public &= ~bit(card);
        auto [after, won] = play(position, card);
        position = std::move(after);
        arm.taken += won;
        if (trace) {
            trace->path.push_back(card);
            trace->steps.push_back(std::move(batch_step));
            trace->taken = arm.taken;
        }
    }
    if (record) arm.decisions = log.str();
    return arm;
}

void write_arm(std::ostream& out, const Arm& arm) {
    out << "{\"tricks\":" << arm.taken << ",\"path\":";
    write_array(out, arm.path);
    out << ",\"decisions\":[" << arm.decisions << "]}";
}
}

std::span<const ExperimentPolicy> experiment_policies() { return policies; }
const ExperimentPolicy& experiment_policy(std::string_view id) {
    for (const auto& policy : policies) if (policy.id == id) return policy;
    throw std::invalid_argument("unsupported experiment policy revision");
}
int experiment_choice(const ExperimentPolicy& policy, const InformationSet& x, const std::vector<TrainingEstimate>& moves) {
    if (!valid_game(x.trump, x.misere))
        throw std::invalid_argument("invalid policy or unsupported game");
    // Evaluator rows are strictly in ascending card order. select_move retains
    // the first row on ties, preserving the historical lower-card-ID rule.
    if (!std::is_sorted(moves.begin(), moves.end(), [](const auto& a, const auto& b) { return a.card < b.card; }))
        throw std::invalid_argument("unordered experiment estimates");
    return select_move(x, moves, experiment_policy(policy.id).policy, 0);
}
ExperimentSampling experiment_sampling(std::string_view id) {
    if (id == uniform_id) return ExperimentSampling::Uniform;
    if (id == legacy_id) return ExperimentSampling::LegacyReplacement;
    throw std::invalid_argument("unsupported experiment sampler revision");
}
std::string_view sampling_id(ExperimentSampling method) {
    switch (method) {
        case ExperimentSampling::Uniform: return uniform_id;
        case ExperimentSampling::LegacyReplacement: return legacy_id;
    }
    throw std::invalid_argument("unsupported experiment sampler revision");
}

std::uint64_t bounded_random(std::mt19937_64& rng, std::uint64_t bound) {
    if (bound == 0) throw std::invalid_argument("empty random range");
    const std::uint64_t threshold = (0 - bound) % bound;
    for (;;) if (auto draw = rng(); draw >= threshold) return draw % bound;
}

std::vector<std::uint64_t> experiment_ranks(std::uint64_t support, unsigned budget, std::uint64_t seed,
                                           const std::function<void()>& check) {
    if (!support || !budget || budget > 10000) throw std::invalid_argument("invalid support or sample budget");
    if (support <= budget) {
        std::vector<std::uint64_t> ranks(support);
        std::iota(ranks.begin(), ranks.end(), std::uint64_t{0});
        return ranks;
    }
    // Floyd's sampling algorithm chooses a uniform subset in O(K) storage.
    // Offset iteration avoids overflow at the largest representable support.
    std::unordered_set<std::uint64_t> selected;
    selected.reserve(budget);
    std::mt19937_64 rng(seed);
    for (unsigned i = 0; i < budget; ++i) {
        if (check) check();
        auto rank = support - budget + i;
        if (!selected.insert(bounded_random(rng, rank + 1)).second) selected.insert(rank);
    }
    std::vector<std::uint64_t> ranks(selected.begin(), selected.end());
    std::sort(ranks.begin(), ranks.end());
    return ranks;
}

InformationSet experiment_observation(const Position& position, Mask public_remaining, const std::array<Mask, seats>& exclusions) {
    int actor = position.next();
    Mask own = position.hand[actor];
    InformationSet view{actor, position.leader, position.declarer, position.trump, position.misere, own,
                        public_remaining & ~own, {}, exclusions, position.table};
    for (int i = 0; i < seats; ++i) view.remaining[i] = std::popcount(position.hand[i]);
    return view;
}

ExperimentEstimate experiment_estimate(const InformationSet& x, int taken, unsigned budget, std::uint64_t seed,
                                       ExperimentSampling method, const std::function<void()>& check) {
    if (!budget || budget > 10000 || taken < 0 || taken > 10) throw std::invalid_argument("invalid experiment budget or score");
    sampling_id(method);
    if (check) check();
    PreparedSampler sampler(x, check);
    Mask legal_moves = actor_legal(x);
    if (!legal_moves) throw std::invalid_argument("finished experiment decision");
    ExperimentEstimate result;
    result.support = sampler.world_count(); // Inconsistent inputs fail during preparation, even on a forced move.
    if (std::has_single_bit(legal_moves)) {
        result.method = "forced";
        return result;
    }
    bool maximize = (x.observer == x.declarer) != x.misere;
    if (method == ExperimentSampling::Uniform) {
        auto ranks = experiment_ranks(result.support, budget, seed, check);
        result.method = result.support <= budget ? "exhaustive" : "uniform-distinct";
        result.unique = static_cast<unsigned>(ranks.size());
        for (auto rank : ranks) {
            if (check) check();
            add_world(result, evaluate_interruptible(sampler.at(rank), check), legal_moves, maximize, taken);
        }
    } else {
        result.method = "legacy-replacement";
        std::mt19937_64 rng(seed);
        std::map<std::array<Mask, seats>, std::vector<Move>> solved;
        for (unsigned i = 0; i < budget; ++i) {
            if (check) check();
            auto sampled = sampler.draw(rng);
            auto world = solved.find(sampled.hand);
            if (world == solved.end()) world = solved.emplace(sampled.hand, evaluate_interruptible(sampled, check)).first;
            add_world(result, world->second, legal_moves, maximize, taken);
        }
        result.unique = static_cast<unsigned>(solved.size());
    }
    if (check) check();
    for (auto& move : result.moves) move.mean /= result.denominator;
    return result;
}

std::uint64_t experiment_analysis_seed(std::uint64_t seed) {
    // SplitMix64 finalizer defines the v1 analysis substream domain.
    seed += 0x9e3779b97f4a7c15ull;
    seed = (seed ^ (seed >> 30)) * 0xbf58476d1ce4e5b9ull;
    seed = (seed ^ (seed >> 27)) * 0x94d049bb133111ebull;
    return seed ^ (seed >> 31);
}

std::vector<ExperimentTask> experiment_tasks(const ExperimentConfig& config, const std::function<void()>& check) {
    if (!config.deals || config.deals > 10000 || !config.budget || config.budget > 10000 || config.cards < 1 || config.cards > 10 || !valid_game(config.trump, config.misere))
        throw std::invalid_argument("invalid paired experiment configuration");
    for (auto id : {config.reference, config.candidate, config.opponents}) experiment_policy(id);
    bool legacy = config.sampling == ExperimentSampling::LegacyReplacement;
    sampling_id(config.sampling);
    std::mt19937_64 deal_rng(config.seed), analysis_rng(config.analysis_root.value_or(experiment_analysis_seed(config.seed)));
    std::array<int, deck> ids;
    std::iota(ids.begin(), ids.end(), 0);
    std::vector<ExperimentTask> tasks(config.deals);
    for (unsigned deal = 0; deal < config.deals; ++deal) {
        if (check) check();
        auto& task = tasks[deal];
        if (legacy) std::shuffle(ids.begin(), ids.end(), deal_rng);
        else for (unsigned i = deck - 1; i > 0; --i) std::swap(ids[i], ids[bounded_random(deal_rng, i + 1)]);
        for (unsigned i = 0; i < config.cards * seats; ++i) task.position.hand[i % seats] |= bit(ids[i]);
        task.position.trump = config.trump;
        task.position.misere = config.misere;
        task.position.leader = deal % seats;
        task.position.declarer = deal / seats % seats;
        // Historical interleaving is part of the legacy protocol. Both arms
        // still use the same per-seat substream, independent of execution order.
        for (auto& key : task.analysis) key = legacy && !config.analysis_root ? deal_rng() : analysis_rng();
    }
    return tasks;
}

int experiment_signed_tricks(const Position& position, int tested, int taken) {
    return ((tested == position.declarer) != position.misere) ? taken : -taken;
}

std::string experiment_deal(const ExperimentConfig& config, const ExperimentTask& task, unsigned index,
                            const std::function<void()>& check) {
    const auto& a_policy = experiment_policy(config.reference);
    const auto& b_policy = experiment_policy(config.candidate);
    const auto& opponent = experiment_policy(config.opponents);
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "{\"index\":" << index << ",\"hands\":";
    write_array(out, task.position.hand);
    out << ",\"leader\":" << task.position.leader << ",\"declarer\":" << task.position.declarer << ",\"seats\":[";
    for (int seat = 0; seat < seats; ++seat) {
        auto a = run_arm(task.position, seat, a_policy, opponent, config.cards, config.budget, config.sampling, task.analysis[seat], true, check);
        auto b = run_arm(task.position, seat, b_policy, opponent, config.cards, config.budget, config.sampling, task.analysis[seat], true, check);
        auto mismatch = std::mismatch(a.path.begin(), a.path.end(), b.path.begin(), b.path.end());
        int first = mismatch.first == a.path.end() ? -1 : int(mismatch.first - a.path.begin());
        int delta = experiment_signed_tricks(task.position, seat, b.taken - a.taken);
        if (seat) out << ',';
        out << "{\"tested\":" << seat << ",\"stream\":\"" << task.analysis[seat] << "\",\"delta\":" << delta
            << ",\"firstDivergence\":" << first << ",\"a\":";
        write_arm(out, a);
        out << ",\"b\":";
        write_arm(out, b);
        out << '}';
    }
    out << "]}";
    return out.str();
}

std::string batch_deal(const ExperimentConfig& config, unsigned index, const std::function<void()>& check) {
    if (!config.deals || config.deals > 10000 || index >= config.deals || !config.budget || config.budget > 10000 ||
        config.cards < 1 || config.cards > 10 || !valid_game(config.trump, config.misere) || !config.analysis_root ||
        config.sampling != ExperimentSampling::Uniform)
        throw std::invalid_argument("invalid indexed batch configuration");
    const auto& policy = experiment_policy(config.reference);
    Position position;
    position.trump = config.trump;
    position.misere = config.misere;
    position.leader = index % seats;
    position.declarer = index / seats % seats;
    std::mt19937_64 deal_rng(experiment_analysis_seed(config.seed + index));
    std::array<int, deck> ids;
    std::iota(ids.begin(), ids.end(), 0);
    for (unsigned i = deck - 1; i > 0; --i) std::swap(ids[i], ids[bounded_random(deal_rng, i + 1)]);
    for (unsigned i = 0; i < config.cards * seats; ++i) position.hand[i % seats] |= bit(ids[i]);
    const auto seed = experiment_analysis_seed((*config.analysis_root ^ 0x7d312fc3a5b16b29ull) + index);
    BatchTrace trace;
    trace.path.reserve(config.cards * seats);
    trace.steps.reserve(config.cards * seats);
    std::string_view status = "complete";
    std::string diagnostic;
    try {
        run_arm(position, position.declarer, policy, policy, config.cards, config.budget,
                config.sampling, seed, true, check, &trace);
    } catch (const BatchStop& stop) {
        status = stop.reason;
    } catch (const std::logic_error& error) {
        status = "engine-error";
        diagnostic = error.what();
    }
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "{\"index\":" << index << ",\"status\":";
    write_json_text(out, status);
    out << ",\"diagnostic\":";
    write_json_text(out, diagnostic);
    out << ",\"hands\":";
    write_array(out, position.hand);
    out << ",\"leader\":" << position.leader << ",\"declarer\":" << position.declarer
        << ",\"tricks\":" << trace.taken << ",\"path\":";
    write_array(out, trace.path);
    out << ",\"decisions\":[";
    for (std::size_t n = 0; n < trace.steps.size(); ++n) {
        if (n) out << ',';
        out << trace.steps[n];
    }
    out << "]}";
    return out.str();
}

std::string batch_decision(const InformationSet& info, int taken, unsigned budget, std::uint64_t key,
                           const ExperimentPolicy& policy, const std::function<void()>& check) {
    const auto result = experiment_estimate(info, taken, budget, key, ExperimentSampling::Uniform, check);
    std::ostringstream out;
    out.imbue(std::locale::classic());
    write_batch_decision(out, info, taken, key, policy, result);
    return out.str();
}

SeatDeltas experiment_deltas(const ExperimentConfig& config, const ExperimentTask& task) {
    const auto& a_policy = experiment_policy(config.reference);
    const auto& b_policy = experiment_policy(config.candidate);
    const auto& opponent = experiment_policy(config.opponents);
    SeatDeltas result{};
    for (int seat = 0; seat < seats; ++seat) {
        auto a = run_arm(task.position, seat, a_policy, opponent, config.cards, config.budget, config.sampling, task.analysis[seat], false, {});
        auto b = run_arm(task.position, seat, b_policy, opponent, config.cards, config.budget, config.sampling, task.analysis[seat], false, {});
        result[seat] = experiment_signed_tricks(task.position, seat, b.taken - a.taken);
    }
    return result;
}

ExperimentSummary experiment_summary(std::span<const SeatDeltas> results) {
    ExperimentSummary summary;
    double sum = 0, squares = 0;
    for (const auto& row : results) {
        for (int delta : row) {
            summary.wins += delta > 0;
            summary.ties += delta == 0;
            summary.losses += delta < 0;
        }
        double mean = std::accumulate(row.begin(), row.end(), 0) / double(seats);
        sum += mean;
        squares += mean * mean;
    }
    summary.deals = static_cast<unsigned>(results.size());
    if (summary.deals) summary.mean = sum / summary.deals;
    if (summary.deals > 1)
        summary.standard_error = std::sqrt(std::max(0.0, (squares - sum * sum / summary.deals) / (summary.deals - 1) / summary.deals));
    return summary;
}
}
