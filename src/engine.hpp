#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <random>
#include <functional>
namespace pref {
// IDs: suit S,H,D,C; rank A,K,Q,J,T,9,8,7. No-trump = 4.
using Mask=std::uint32_t;
constexpr int seats=3, suits=4, ranks=8, deck=32, no_trump=4;
constexpr Mask bit(int c){return Mask{1}<<c;}
struct Position {
    std::array<Mask,seats> hand{};
    int leader=0, declarer=0, trump=no_trump;
    bool misere=false;
    std::vector<int> table; // chronological, at most two cards
    int next() const {return (leader+static_cast<int>(table.size()))%seats;}
};
struct Move {int card; int tricks;};
void validate(const Position&);
Mask legal(const Position&);
// Apply legal move, return resulting position and incremental declarer tricks.
std::pair<Position,int> play(const Position&,int card);
int exhaustive(const Position&);
int optimized(const Position&);
int optimized_uncached(const Position&);
int optimized_reuse_experimental(const Position&);
struct SolverMetrics {std::uint64_t solves=0,hits=0;};
void reset_solver_metrics(bool clear_cache=false);
SolverMetrics solver_metrics();
// Read-only snapshot. Uses try_lock: false means solver/install busy,
// caller must keep the previous sample and label it stale. No search,
// cache clear, counter reset, hidden position data or per-node instrumentation.
struct EngineDiagnostics {
    SolverMetrics root{};
    struct Database {bool loaded=false;std::uint64_t entries=0,hits=0,misses=0;};
    std::array<Database,2> databases{}; // depths 3, 4
};
bool try_engine_diagnostics(EngineDiagnostics&);
std::vector<Move> evaluate(const Position&);
std::vector<Move> evaluate_interruptible(const Position&,const std::function<void()>& check);
std::vector<Move> evaluate_uncached(const Position&);
// No full position input: only observer hand, public history-derived constraints.
struct InformationSet {
    int observer=0, leader=0, declarer=0, trump=no_trump;
    bool misere=false;
    Mask own=0, unseen=0; // includes unknown dead/talon/discards
    std::array<int,seats> remaining{};
    std::array<Mask,seats> forbidden{}; // hard exclusions, not bid heuristics
    std::vector<int> table;
};
// Exact uniform draw from all allocations consistent with capacities and exclusions.
Position sample(const InformationSet&,std::mt19937_64&);
Position sample_reference(const InformationSet&,std::mt19937_64&);
class PreparedSampler {
    InformationSet info;std::array<Mask,seats> excluded{};std::vector<int> cards;int a=0,b=0;
    std::uint64_t count[23][11][11]{};
public:
    explicit PreparedSampler(const InformationSet&,const std::function<void()>& check = {});
    std::uint64_t world_count()const;
    Position draw(std::mt19937_64&)const;
    // Lexicographic allocation unranking, identical feasible support as draw.
    Position at(std::uint64_t rank)const;
};
struct Estimate {int card; double mean_tricks; int votes;};
std::vector<Estimate> compare(const InformationSet&,unsigned samples,std::uint64_t seed);
}
