#include "benchmark.hpp"
#include "experiment.hpp"
#include "process_workers.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>

using namespace pref;

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
template<class Work> void rejects(Work work) {
    try { work(); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("invalid input accepted");
}

InformationSet symmetric(int count) {
    InformationSet x;
    x.remaining = {count, count, count};
    for (int i = 0; i < count; ++i) {
        x.own |= bit(i * 2);
        x.unseen |= bit(8 + i) | bit(16 + i);
    }
    return x;
}

std::vector<Position> brute_worlds(const InformationSet& x, int first, int second) {
    std::vector<Position> worlds;
    auto visit = [&](auto&& recurse, Mask left, Mask a, Mask b) -> void {
        if (!left) {
            if (std::popcount(a) != x.remaining[first] || std::popcount(b) != x.remaining[second]) return;
            Position p{{}, x.leader, x.declarer, x.trump, x.misere, x.table};
            p.hand[x.observer] = x.own;
            p.hand[first] = a;
            p.hand[second] = b;
            worlds.push_back(p);
            return;
        }
        Mask card = left & -left;
        left ^= card;
        if (!(card & x.forbidden[first]) && std::popcount(a) < x.remaining[first]) recurse(recurse, left, a | card, b);
        if (!(card & x.forbidden[second]) && std::popcount(b) < x.remaining[second]) recurse(recurse, left, a, b | card);
        recurse(recurse, left, a, b);
    };
    visit(visit, x.unseen, 0, 0);
    return worlds;
}

void check_enumeration() {
    constexpr std::array expected{2, 6, 20, 70};
    for (int n = 1; n <= 4; ++n) {
        auto x = symmetric(n);
        PreparedSampler sampler(x);
        auto brute = brute_worlds(x, 1, 2);
        std::set<std::array<Mask, seats>> reference, actual;
        for (auto& world : brute) reference.insert(world.hand);
        require(sampler.world_count() == unsigned(expected[n-1]), "binomial support");
        for (auto rank : experiment_ranks(sampler.world_count(), 80, 0)) actual.insert(sampler.at(rank).hand);
        require(actual == reference && actual.size() == brute.size(), "rank bijection against independent recursion");
    }
    // Two cards already in the trick. Observer has one extra card, with one
    // unknown discard and a defender forbidden diamonds by prior public play.
    InformationSet x;
    x.observer = 2;
    x.declarer = 0;
    x.table = {25,26};
    x.own = bit(29) | bit(30) | bit(7);
    x.unseen = bit(8) | bit(9) | bit(16) | bit(17) | bit(27);
    x.remaining = {2,2,3};
    x.forbidden[1] = Mask{255} << 16;
    auto brute = brute_worlds(x, 0, 1);
    auto exact = experiment_estimate(x, 1, 100, 53, ExperimentSampling::Uniform);
    require(exact.support == brute.size() && exact.unique == brute.size() && exact.denominator == brute.size(), "support with discard, unequal counts and void");
    int rows = 0;
    for (auto m : exact.moves) {
        unsigned sum = 0, votes = 0, seen = 0;
        for (const auto& p : brute) {
            auto options = evaluate_uncached(p);
            require(options.size() == 2, "legal set changes between worlds");
            int minimum = 10;
            for (auto r : options) minimum = std::min(minimum, r.tricks);
            for (auto r : options) if (r.card == m.card) {
                sum += r.tricks + 1;
                votes += r.tricks == minimum;
                ++seen;
            }
        }
        require(seen == exact.denominator && m.mean == double(sum) / seen && votes == m.votes && !m.zero,
                "shared worlds, mean, votes and actual denominator");
        ++rows;
    }
    require(rows == 2, "every legal club evaluated");
    x.forbidden[0] = x.unseen;
    rejects([&] { experiment_estimate(x, 0, 4, 0, ExperimentSampling::Uniform); });
    rejects([] { experiment_ranks(0, 4, 0); });
}

void check_budget() {
    auto x = symmetric(2);
    for (unsigned budget : {5u,6u,7u}) {
        auto evaluation = experiment_estimate(x, 0, budget, 34, ExperimentSampling::Uniform);
        require(evaluation.support == 6 && evaluation.denominator == std::min(6u,budget) &&
                evaluation.unique == evaluation.denominator &&
                evaluation.method == (budget < 6 ? "uniform-distinct" : "exhaustive"), "K−1/K/K+1 semantics");
    }
    x.forbidden[1] = ~Mask{bit(8) | bit(9)};
    auto singleton = experiment_estimate(x, 0, 100, 8, ExperimentSampling::Uniform);
    require(singleton.support == 1 && singleton.unique == 1 && singleton.denominator == 1, "singleton exact enumeration");
    auto legacy = experiment_estimate(x, 0, 8, 8, ExperimentSampling::LegacyReplacement);
    require(legacy.support == 1 && legacy.unique == 1 && legacy.denominator == 8, "legacy multiplicity");
    auto forced = experiment_estimate(symmetric(1), 0, 100, 8, ExperimentSampling::Uniform);
    require(forced.method == "forced" && forced.support == 2 && forced.unique == 0 && forced.denominator == 0 && forced.moves.empty(), "forced action bypass");

    // Predeclared sanity bound: E=300 at N=70, K=7, 3000 seeded trials.
    // Tolerance 75 is over four marginal binomial standard deviations.
    std::array<int, 70> inclusion{};
    for (int seed = 0; seed < 3000; ++seed) {
        auto ranks = experiment_ranks(70, 7, seed);
        require(ranks == experiment_ranks(70, 7, seed) && ranks.size() == 7 && ranks.back() < 70 &&
                std::adjacent_find(ranks.begin(), ranks.end()) == ranks.end(), "distinct repeatable ranks");
        for (auto rank : ranks) ++inclusion[rank];
    }
    for (int count : inclusion) require(std::abs(count - 300) <= 75, "uniform inclusion sanity");
    auto large = experiment_ranks(9000000000ull, 10000, 20261214);
    require(large.size() == 10000 && large.back() < 9000000000ull, "bounded memory at large support");
    unsigned checkpoints = 0;
    bool cancelled = false;
    try { experiment_estimate(symmetric(4), 0, 70, 0, ExperimentSampling::Uniform, [&] {
        if (++checkpoints == 4) throw std::runtime_error("cancel");
    }); } catch (const std::runtime_error&) { cancelled = true; }
    require(cancelled && checkpoints == 4, "cancellation during world evaluation");
    std::cout << "n=2,6,20,70; uniform inclusion min=" << *std::min_element(inclusion.begin(),inclusion.end())
              << " max=" << *std::max_element(inclusion.begin(),inclusion.end()) << '\n';
}

void check_paired() {
    auto policies = experiment_policies();
    require(policies.size() == 2 && policies[0].id == "voting@1" && policies[1].id == "expected-tricks@1", "versioned registry");
    rejects([] { experiment_policy("expected-tricks@2"); });
    rejects([] { experiment_sampling("legacy"); });
    auto x = symmetric(2);
    auto rows = std::vector<TrainingEstimate>{{0,1.0,2,0},{2,2.0,1,0}};
    require(experiment_choice(policies[0],x,rows) == 0 && experiment_choice(policies[1],x,rows) == 2, "distinct objectives");
    x.misere = true;
    require(experiment_choice(policies[1],x,rows) == 0, "misere declarer minimizes");
    x.trump = 0;
    rejects([&] { experiment_choice(policies[0],x,rows); });
    x.trump = no_trump;
    rows[1] = {2,1.0,2,0};
    require(experiment_choice(policies[0],x,rows) == 0 && experiment_choice(policies[1],x,rows) == 0, "stable tie");

    ExperimentConfig config{9,7,4,6,no_trump,true,ExperimentSampling::Uniform,
                            policies[0].id,policies[1].id,policies[0].id};
    auto tasks = experiment_tasks(config);
    auto counts = process_deals<SeatDeltas>(config.deals,1,[&](unsigned i){return experiment_deltas(config,tasks[i]);});
#if defined(__linux__) && !defined(__ANDROID__)
    require(counts == process_deals<SeatDeltas>(config.deals,2,[&](unsigned i){return experiment_deltas(config,tasks[i]);}), "worker order independence");
#endif
    bool opponent_changes = false;
    for (unsigned i = 0; i < tasks.size(); ++i) {
        require(tasks[i].position.leader == int(i%3) && tasks[i].position.declarer == int(i/3%3), "seat balance");
        auto swap = config;
        std::swap(swap.reference,swap.candidate);
        auto inverted = experiment_deltas(swap,tasks[i]);
        for (int s = 0; s < seats; ++s) require(inverted[s] == -counts[i][s], "paired objective A/B inversion");
        auto control = config;
        control.candidate = control.reference;
        require(experiment_deltas(control,tasks[i]) == SeatDeltas{}, "A/A all tied");
        auto changed = config;
        changed.opponents = changed.candidate;
        auto original = experiment_deal(config,tasks[i],i);
        auto alternative = experiment_deal(changed,tasks[i],i);
        // Check an observable outcome change, not just the changed policy name.
        opponent_changes |= experiment_deltas(changed,tasks[i]) != counts[i];
        require(original == experiment_deal(config,tasks[i],i) && alternative != original, "deterministic serialized pair and opponent provenance");
    }
    require(opponent_changes, "opponent setting changes measured decisions on the fixed fixture");
    unsigned seed_steps = 0;
    auto decisive = symmetric(3);
    auto a = experiment_estimate(decisive, 0, 7, tasks[0].analysis[0], ExperimentSampling::LegacyReplacement);
    auto b = compare(decisive, 7, tasks[0].analysis[0]);
    for (auto m : b) {
        auto row = a.moves[seed_steps++];
        require(m.card == row.card && m.votes == int(row.votes) && m.mean_tricks == row.mean, "legacy compare parity");
    }
    const std::array toy{SeatDeltas{3,0,0},SeatDeltas{-2,-2,-2},SeatDeltas{3,3,3}};
    auto summary = experiment_summary(toy);
    require(summary.wins == 4 && summary.ties == 2 && summary.losses == 3 &&
            std::abs(summary.mean - 2.0/3) < 1e-12 &&
            std::abs(*summary.standard_error - std::sqrt(19.0/9)) < 1e-12, "deal-cluster standard error");
    require(!experiment_summary(std::span(toy).first(1)).standard_error, "single deal uncertainty absent");
    require(experiment_signed_tricks(tasks[0].position,0,3) == -3 && experiment_signed_tricks(tasks[0].position,1,3) == 3,
            "misere signed utility");
}

void check_information() {
    for (bool misere : {false,true}) for (int actor=0;actor<seats;++actor) {
        auto actual=training_deal(437+actor,4,no_trump,misere);
        actual.leader=actor;
        actual.declarer=1;
        auto changed=actual;
        std::swap(changed.hand[(actor+1)%seats],changed.hand[(actor+2)%seats]);
        require(actual.hand!=changed.hand,"different actual worlds");
        Mask public_cards=actual.hand[0]|actual.hand[1]|actual.hand[2];
        auto left=experiment_observation(actual,public_cards,{}), right=experiment_observation(changed,public_cards,{});
        require(left.own==right.own && left.unseen==right.unseen && left.remaining==right.remaining,"identical public projection");
        for(auto mode:{ExperimentSampling::Uniform,ExperimentSampling::LegacyReplacement}) {
            auto a=experiment_estimate(left,0,17,913,mode), b=experiment_estimate(right,0,17,913,mode);
            require(a.support==b.support&&a.denominator==b.denominator&&a.moves.size()==b.moves.size(),"same feasible model");
            for(unsigned i=0;i<a.moves.size();++i)
                require(a.moves[i].card==b.moves[i].card&&a.moves[i].histogram==b.moves[i].histogram&&a.moves[i].votes==b.moves[i].votes,
                    "concealed allocation must not change estimates");
            for(const auto& policy:experiment_policies())
                require(experiment_choice(policy,left,a.moves)==experiment_choice(policy,right,b.moves),"concealed allocation must not change action");
        }
    }
}

void check_seed_protocol() {
    for (auto method:{ExperimentSampling::Uniform,ExperimentSampling::LegacyReplacement}) {
        ExperimentConfig left{3,5,4,6,0,false,method,"voting@1","expected-tricks@1","voting@1",913};
        auto right=left;
        right.seed=7;
        auto a=experiment_tasks(left), b=experiment_tasks(right);
        for (unsigned i=0;i<a.size();++i) {
            require(a[i].position.hand!=b[i].position.hand,"different actual deals");
            require(a[i].analysis==b[i].analysis,"same independent root keeps analysis stream");
        }
        right=left;
        right.analysis_root=914;
        b=experiment_tasks(right);
        for (unsigned i=0;i<a.size();++i) {
            require(a[i].position.hand==b[i].position.hand,"analysis root cannot change generated deal");
            require(a[i].analysis!=b[i].analysis,"different analysis roots choose distinct streams");
        }
    }
}

void check_worker_records() {
    for (auto method:{ExperimentSampling::Uniform,ExperimentSampling::LegacyReplacement}) {
        ExperimentConfig config{9,7,3,378,4,true,method,"voting@1","expected-tricks@1","voting@1",7843};
        auto tasks=experiment_tasks(config);
        auto work=[&](unsigned i) {
            std::array<char,24000> packet{};
            auto record=experiment_deal(config,tasks[i],i);
            require(record.size()<packet.size(),"qualification record capacity");
            std::copy(record.begin(),record.end(),packet.begin());
            return packet;
        };
        auto serial=process_deals<std::array<char,24000>>(config.deals,1,work);
#if defined(__linux__) && !defined(__ANDROID__)
        for (unsigned workers:{2u,3u})
            require(serial==process_deals<std::array<char,24000>>(config.deals,workers,work),"parallel raw numerical parity");
#endif
        require(!serial.empty(),"serial record available");
    }
}

void check_cancellation_recovery() {
    enum class Stop { Requested };
    for (auto mode:{0,4,5}) {
        auto actual=training_deal(70201,10,mode==5?4:mode,mode==5);
        auto before=evaluate(actual);
        reset_solver_metrics(true);
        unsigned polls=0;
        bool stopped=false;
        try {
            evaluate_interruptible(actual,[&]{if (++polls==16) throw Stop::Requested;});
        } catch (Stop) {stopped=true;}
        require(stopped && polls==16,"interruption reached live exact evaluation");
        auto after=evaluate(actual);
        auto warm=evaluate(actual);
        require(before.size()==after.size() && before.size()==warm.size(),"exact candidate cardinality after cancel");
        for (unsigned i=0;i<before.size();++i)
            require(before[i].card==after[i].card && before[i].tricks==after[i].tricks
                && after[i].tricks==warm[i].tricks,"interrupted search cannot contaminate resumed results");
    }
}

}

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::invalid_argument("expected enumeration, budget or paired");
        std::string_view test(argv[1]);
        if (test == "enumeration") check_enumeration();
        else if (test == "budget") check_budget();
        else if (test == "paired") check_paired();
        else if (test == "information") check_information();
        else if (test == "seed") check_seed_protocol();
        else if (test == "worker-records") check_worker_records();
        else if (test == "cancellation-recovery") check_cancellation_recovery();
        else throw std::invalid_argument("unrecognized case");
        std::cout << test << " passed\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
