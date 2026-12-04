#pragma once
#include "competitive.hpp"
#include <cstdint>
namespace pref::competitive {
struct ContractOrderView {
    Mask twelve;
    Auction auction;
    Convention convention;
};
struct ContractOrder {
    int bid=-1;
    Mask discard=0;
    bool operator==(const ContractOrder&) const = default;
};
// A single common sequence of winning leads, NOT a per-world DD bound.
// Empty on opponent's lead. It need not find every guaranteed trick.
struct CashCertificate {
    std::vector<int> leads;
    int lower() const {return static_cast<int>(leads.size());}
};
CashCertificate cash_certificate(const ContractOrderView&,ContractOrder);
// Within each uninterrupted run of cards in the known twelve, retain the
// highest representatives. Both hands have the same ordering against every
// unseen rank. No behavioral assumptions; only exact rank equivalence.
Mask canonical_discard(Mask twelve,Mask discard);
struct OrderEvaluation {
    ContractOrder order;
    std::array<unsigned,11> histogram{};
    std::int64_t score3=0;
    int guaranteed=0;
    bool operator==(const OrderEvaluation&) const = default;
};
struct OrderConfig {
    unsigned discovery,confirmation;
    double alpha; // one-sided per-decision error budget, not a strategic bonus
};
struct OrderSearch {
    ContractOrder chosen, fallback, challenger, baseline;
    unsigned legal_orders=0,equivalence_orders=0,dominated_orders=0;
    unsigned discovery_worlds=0,confirmation_worlds=0;
    std::uint64_t dd_requests=0;
    bool proven_optimum=false,confirmed=false;
    int chosen_lower=0;
    double confirmation_delta3=0,confirmation_lcb3=0;
    std::vector<OrderEvaluation> discovery;
};
// Conditional single-whist, linearized three-player marginal settlement.
int single_whist_score3(int bid,int tricks,Convention convention);
// Separate seeds for independent discovery and confirmation. IID uniform
// allocations (with replacement); no actual deal or hidden hands enter.
OrderSearch search_order(const ContractOrderView&,OrderConfig,std::uint64_t analysis_seed);
std::vector<OrderEvaluation> evaluate_orders(const ContractOrderView&,
    const std::vector<ContractOrder>&,unsigned worlds,std::uint64_t analysis_seed);
// Fixed-sample one-sided Hoeffding lower bound for paired score differences.
// The range must be a proved bound, not an observed range.
double paired_lower_bound(double mean,double lo,double hi,unsigned n,double alpha);
}
