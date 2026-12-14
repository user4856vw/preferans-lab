#include "experiment.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <sys/resource.h>
#include <time.h>

namespace {
using namespace pref;

template<class T> void array(std::ostream& out, const T& values) {
    out << '[';
    bool first = true;
    for (const auto& value : values) {
        if (!first) out << ',';
        out << value;
        first = false;
    }
    out << ']';
}
InformationSet information(std::istream& in) {
    InformationSet x{};
    int count, misere;
    in >> x.observer >> x.leader >> x.declarer >> x.trump >> misere >> x.own >> x.unseen;
    x.misere = misere;
    for (auto& n : x.remaining) in >> n;
    for (auto& mask : x.forbidden) in >> mask;
    in >> count;
    for (int i = 0, c; i < count; ++i) { in >> c; x.table.push_back(c); }
    if (!in) throw std::invalid_argument("invalid probe input");
    return x;
}
void estimates(std::ostream& out, const InformationSet& x, int budget, std::uint64_t seed, int mode) {
    auto sampler = PreparedSampler(x);
    auto method = mode ? ExperimentSampling::LegacyReplacement : ExperimentSampling::Uniform;
    auto e = experiment_estimate(x, 0, budget, seed, method);
    out << "{\"support\":" << e.support << ",\"unique\":" << e.unique << ",\"denom\":" << e.denominator
        << ",\"method\":\"" << e.method << "\",\"worlds\":[";
    std::mt19937_64 legacy(seed);
    auto ranks = mode ? std::vector<std::uint64_t>(e.denominator) : e.denominator ?
        experiment_ranks(e.support, budget, seed) : std::vector<std::uint64_t>{};
    bool first = true;
    for (auto rank : ranks) {
        if (!first) out << ',';
        array(out, (mode ? sampler.draw(legacy) : sampler.at(rank)).hand);
        first = false;
    }
    Position actor{{}, x.leader, x.declarer, x.trump, x.misere, x.table};
    actor.hand[x.observer] = x.own;
    auto legal_moves = legal(actor);
    out << "],\"legal\":" << legal_moves << ",\"choices\":[";
    first = true;
    for (const auto& policy : experiment_policies()) {
        if (!first) out << ',';
        out << (e.moves.empty() ? int(std::countr_zero(legal_moves)) : experiment_choice(policy, x, e.moves));
        first = false;
    }
    out << "],\"estimates\":[";
    first = true;
    for (const auto& m : e.moves) {
        if (!first) out << ',';
        out << '[' << m.card << ',' << std::llround(m.mean * e.denominator) << ',' << m.votes << ',' << m.zero << ']';
        first = false;
    }
    out << "]}";
}
std::int64_t cpu_ns() {
    timespec stamp{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &stamp);
    return stamp.tv_sec * 1000000000LL + stamp.tv_nsec;
}
void run(std::istream& in, std::ostream& out) {
    std::string kind;
    in >> kind;
    if (kind == "allocation") {
        auto x = information(in);
        PreparedSampler s(x);
        auto n = s.world_count();
        out << "{\"support\":" << n << ",\"worlds\":[";
        for (std::uint64_t rank = 0, count = n <= 2000 ? n : 3; rank < count; ++rank) {
            if (rank) out << ',';
            array(out, s.at(n <= 2000 ? rank : rank * (n - 1) / 2).hand);
        }
        bool rejects = false;
        try { s.at(n); } catch (const std::invalid_argument&) { rejects = true; }
        bool rejects_large = false;
        try { s.at(UINT64_MAX); } catch (const std::invalid_argument&) { rejects_large = true; }
        out << "],\"rejects_end\":" << rejects << ",\"rejects_max\":" << rejects_large << '}';
    } else if (kind == "estimate" || kind == "isolate") {
        auto x = information(in);
        int budget, mode;
        std::uint64_t seed;
        in >> budget >> seed >> mode;
        if (kind == "isolate") {
            Position a{{}, x.leader, x.declarer, x.trump, x.misere, x.table}, b = a;
            for (auto& hand : a.hand) in >> hand;
            for (auto& hand : b.hand) in >> hand;
            reset_solver_metrics(true);
            auto first = experiment_observation(a, x.own | x.unseen, x.forbidden);
            estimates(out, first, budget, seed, mode);
            // Resolve actual positions in a different history before the repeated actor-local call.
            optimized(b);
            optimized(a);
            auto second = experiment_observation(b, x.own | x.unseen, x.forbidden);
            out << '\n';
            estimates(out, second, budget, seed, mode);
        } else {
            estimates(out, x, budget, seed, mode);
        }
    } else if (kind == "sample") {
        std::uint64_t n, seed;
        unsigned budget, count;
        in >> n >> budget >> seed >> count;
        out << '[';
        for (unsigned i = 0; i < count; ++i) {
            if (i) out << ',';
            array(out, experiment_ranks(n, budget, seed + i));
        }
        out << ']';
    } else if (kind == "objective") {
        int seat, misere;
        in >> seat >> misere;
        InformationSet x{};
        x.observer = seat;
        x.declarer = 0;
        x.misere = misere;
        std::vector<TrainingEstimate> moves(3);
        for (int i = 0; i < 3; ++i) {
            moves[i].card = i;
            in >> moves[i].votes >> moves[i].mean;
        }
        array(out, std::array{experiment_choice(experiment_policy("voting@1"), x, moves),
                              experiment_choice(experiment_policy("expected-tricks@1"), x, moves)});
    } else if (kind == "seed") {
        std::uint64_t seed;
        in >> seed;
        ExperimentConfig c{1,1,2,seed,4,false,ExperimentSampling::Uniform,"voting@1","voting@1","voting@1"};
        array(out, experiment_tasks(c).front().analysis);
    } else if (kind == "deal") {
        unsigned cards, budget, cancel_ms, deal;
        std::uint64_t seed;
        int trump, misere, legacy;
        std::string a, b, opponents;
        in >> seed >> cards >> budget >> trump >> misere >> legacy >> cancel_ms >> deal >> a >> b >> opponents;
        ExperimentConfig c{deal+1,budget,cards,seed,trump,bool(misere),legacy?ExperimentSampling::LegacyReplacement:
            ExperimentSampling::Uniform,a,b,opponents};
        using Clock = std::chrono::steady_clock;
        auto at = Clock::now();
        auto elapsed = [&] { return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-at).count(); };
        auto cpu_start = cpu_ns();
        unsigned checks = 0;
        std::int64_t max_gap = 0, last_check = 0;
        std::atomic<std::int64_t> requested{0};
        std::string result = "null";
        reset_solver_metrics(true);
        std::mutex mutex;
        std::condition_variable done;
        bool finished = false, interrupted = false;
        std::jthread requester;
        if (cancel_ms) requester=std::jthread([&] {
            std::unique_lock lock(mutex);
            if (!done.wait_until(lock, at+std::chrono::milliseconds(cancel_ms),[&] { return finished; }))
                requested=elapsed();
        });
        auto check = [&] {
            auto now = elapsed();
            max_gap = std::max(max_gap, now-last_check);
            if (requested.load()) throw 1;
            ++checks;
            last_check = now;
        };
        try {
#ifdef QUALIFICATION_START_CHECK
            const auto tasks = experiment_tasks(c,check);
#else
            const auto tasks = experiment_tasks(c);
#endif
            result = experiment_deal(c, tasks.back(), deal, check);
        } catch (int) { interrupted = true; }
        auto end = elapsed();
        auto cpu = cpu_ns()-cpu_start;
        {
            std::lock_guard lock(mutex);
            finished=true;
        }
        done.notify_one();
        if (requester.joinable()) requester.join();
        rusage usage{};
        getrusage(RUSAGE_SELF,&usage);
        auto m = solver_metrics();
        out << "{\"probe_origin_ns\":"
            << std::chrono::duration_cast<std::chrono::nanoseconds>(at.time_since_epoch()).count()
            << ",\"checks\":" << checks << ",\"request_ns\":" << requested.load() << ",\"last_progress_ns\":" << last_check
            << ",\"longest_poll_gap_ns\":" << std::max(max_gap,end-last_check) << ",\"ack_ns\":" << (interrupted ? end : 0)
            << ",\"wall_ns\":" << end << ",\"cpu_ns\":" << cpu << ",\"peak_rss_kib\":" << usage.ru_maxrss
            << ",\"solves\":" << m.solves << ",\"hits\":" << m.hits << ",\"result\":" << result << '}';
    } else {
        throw std::invalid_argument("unknown command");
    }
}
}
int main() {
    for (std::string line; std::getline(std::cin,line);) {
        try {
            std::istringstream input(line);
            std::ostringstream result;
            run(input,result);
            std::cout << result.str() << std::endl;
        } catch (const std::exception& e) {
            std::cerr << e.what() << '\n';
            std::cout << "null" << std::endl;
        }
    }
}
