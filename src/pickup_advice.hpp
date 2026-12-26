#pragma once
#include "engine.hpp"
#include <functional>
#include <memory>

namespace pref::pickup {
// V1 is a historical replay policy. V2 samples distinct worlds and prefers a
// higher ordinary contract at equal empirical success. Never reinterpret v1.
enum class Policy { RiskFirstV1, SuccessThenLevelV2 };
inline constexpr unsigned v1_bot_worlds=8, v2_bot_worlds=32;
// Public actor-local request. No actual deal seed, opposing holdings,
// real-world allocation, private controller, or full Position crosses here.
// allowed is the legal final bid bitmask, not a pre-auction bid list.
// required is a user's partial or confirmed discard (0, 1 or 2 cards).
struct Request {
    Mask twelve=0,required=0,allowed=0;
    int leader=0;
    std::uint64_t analysis_seed=0;
    Policy policy=Policy::RiskFirstV1;
    bool operator==(const Request&) const=default;
};
struct ContractChoice {int bid=-1;Mask discard=0;int successes=-1,merit=0;};
// Empirical success selector, not calibrated scoring utility.
ContractChoice choose_contract(Request,unsigned worlds);
struct Row {
    int mode=0;
    Mask discard=0;
    std::array<unsigned,11> histogram{};
    bool operator==(const Row&) const=default;
};
struct Result {
    unsigned worlds=0,legal_discards=0,candidate_keys=0,dd_requests=0;
    unsigned unique_worlds=0;
    std::vector<Row> rows;
    bool operator==(const Result&) const=default;
};
ContractChoice recommend_contract(const Request&,const Result&);
// Monotonic, cumulative, uniform common-world samples. V2 uses distinct
// assignments without replacement; historical v1 retains its old generator.
// Cancellation is checked between DD calls, not inside the solver.
class Search {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    explicit Search(Request);
    ~Search();
    Search(const Search&)=delete;
    Search& operator=(const Search&)=delete;
    Result advance(unsigned worlds,const std::function<bool()>& cancelled={});
};
}
