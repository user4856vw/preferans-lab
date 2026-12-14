#include "benchmark.hpp"
#include "experiment.hpp"
#include "process_workers.hpp"
#include <iomanip>
#include <sstream>

namespace pref {
std::string benchmark(unsigned deals, unsigned samples, unsigned cards, std::uint64_t seed, int trump, bool misere,
                      unsigned workers) {
    ExperimentConfig config{deals, samples, cards, seed, trump, misere, ExperimentSampling::LegacyReplacement,
                            "voting@1", "expected-tricks@1", "voting@1"};
    auto tasks = experiment_tasks(config);
    unsigned actual = resolve_workers(workers, deals);
    if (workers != 1) std::fprintf(stderr, "workers: %u (auto capacity %u)\n", actual, available_workers());
    auto results = process_deals<SeatDeltas>(deals, actual, [&](unsigned deal) {
        return experiment_deltas(config, tasks[deal]);
    });
    auto summary = experiment_summary(results);
    std::ostringstream out;
    out << std::fixed << std::setprecision(5);
    out << "{\"deals\":" << deals << ",\"paired_seat_runs\":" << std::uint64_t(deals) * seats
        << ",\"samples_per_move\":" << samples << ",\"cards_per_hand\":" << cards
        << ",\"seed\":" << seed << ",\"trump\":" << trump << ",\"misere\":" << (misere ? "true" : "false")
        << ",\"mean_signed_trick_delta\":" << summary.mean << ",\"cluster_standard_error\":";
    if (summary.standard_error) out << *summary.standard_error;
    else out << "null";
    out << ",\"wins\":" << summary.wins << ",\"ties\":" << summary.ties << ",\"losses\":" << summary.losses << '}';
    return out.str();
}
}
