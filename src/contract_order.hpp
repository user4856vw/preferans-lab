#pragma once
#include "competitive.hpp"
#include <cstdint>
namespace pref::competitive {
// The decision boundary contains only the declarer's own twelve cards and
// public auction/convention data. No TableDeal, actual opponent masks, or
// deal-generation seed can enter this selector.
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
struct OrderEvaluation {
    ContractOrder order;
    std::array<unsigned,11> histogram{};
    std::int64_t score3=0;
    bool operator==(const OrderEvaluation&) const = default;
};
struct OrderSearch {
    OrderEvaluation best,baseline;
    unsigned worlds=0;
    std::uint64_t dd_requests=0;
    std::vector<OrderEvaluation> candidates;
};
// Exact scaled marginal three-player declarer settlement (one active whister,
// current pool not closed). This explicit conditional scenario is NOT full
// pulya utility or a model of opponents' willingness to whist.
int single_whist_score3(int bid,int tricks,Convention convention);
// Analysis seed independent of the hidden deal seed. Every candidate sees
// the same uniformly sampled distinct hypothetical defender allocations.
OrderSearch search_order(const ContractOrderView&,unsigned worlds,std::uint64_t analysis_seed);
// Independent evaluation of fixed decisions, for held-out paired validation.
std::vector<OrderEvaluation> evaluate_orders(const ContractOrderView&,
    const std::vector<ContractOrder>&,unsigned worlds,std::uint64_t analysis_seed);
}
