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
    unsigned audit_min=4,audit_proportional=128; // explicit research sampling budgets
    unsigned comparison=512; // independent comparative selection budget
    unsigned hierarchy_confirmation=2048; // fixed independent family-test budget
};
struct PairedScores {
    unsigned n=0,negative=0,zero=0,positive=0;
    double mean=0,variance=0;
    int minimum=0,maximum=0;
};
struct StratumAudit {
    int first_count=0,second_count=0;
    unsigned population=0,n=0;
    PairedScores scores;
};
struct LevelComparison {
    int bid=-1;
    double mean3=0,lcb3=0; // alternative minus frozen challenger
};
struct Confirmation {
    PairedScores uniform;
    int theoretical_lo=0,theoretical_hi=0;
    double old_hoeffding=0,tight_hoeffding=0,bernstein=0;
    int first_suit=-1,second_suit=-1;
    double weighted_audit_mean=0,weighted_audit_downside=0;
    unsigned audit_worlds=0;
    std::uint64_t dd_requests=0;
    std::vector<StratumAudit> strata;
    bool accepted=false; // baseline gate alone
    bool level_veto=false;
    std::vector<LevelComparison> level_comparisons;
};
struct HierarchyAttempt {
    ContractOrder order;
    double comparison_mean3=0,comparison_lcb3=0;
    double final_mean3=0,final_lcb3=0,audit_mean3=0;
    bool level_veto=false,audited=false,accepted=false;
};
struct OrderSearch {
    ContractOrder chosen, fallback, challenger, baseline;
    unsigned legal_orders=0,equivalence_orders=0,dominated_orders=0;
    unsigned discovery_worlds=0,comparison_worlds=0,confirmation_worlds=0;
    unsigned comparison_keys=0;
    std::uint64_t comparison_requests=0;
    ContractOrder discovery_winner;
    std::uint64_t dd_requests=0;
    bool proven_optimum=false,confirmed=false;
    int chosen_lower=0;
    double confirmation_delta3=0,confirmation_lcb3=0;
    std::vector<OrderEvaluation> discovery,comparison;
    Confirmation confirmation;
    unsigned hierarchy_candidates=0,hierarchy_level_tests=0;
    double hierarchy_alpha=0,hierarchy_level_alpha=0;
    std::vector<HierarchyAttempt> attempts;
};
// Conditional single-whist, linearized three-player marginal settlement.
int single_whist_score3(int bid,int tricks,Convention convention);
// Separate seeds for independent discovery and confirmation. IID uniform
// allocations (with replacement); no actual deal or hidden hands enter.
OrderSearch search_order(const ContractOrderView&,OrderConfig,std::uint64_t analysis_seed);
// Frozen revision 3 control for matched research benchmarks only.
OrderSearch search_order_revision3(const ContractOrderView&,OrderConfig,std::uint64_t analysis_seed);
// Frozen revision 4 control for matched research benchmarks only.
OrderSearch search_order_revision4(const ContractOrderView&,OrderConfig,std::uint64_t analysis_seed);
// Research only: initial discovery prefix, doubling to cfg.discovery.
// Deferral is a resource allocation, not a proof of inferiority.
struct HybridStage {unsigned worlds=0,keys=0,deferred=0;std::uint64_t requests=0;};
struct HybridTrial {ContractOrder order;double mean3=0,base_lcb3=0,reference_lcb3=0;bool accepted=false,audited=false;};
struct HybridLook {unsigned worlds=0,keys=0,eligible=0,deferred=0;std::uint64_t requests=0;double alpha=0;};
struct HybridResult {
    ContractOrder chosen,fallback,reference;
    bool proven_optimum=false,confirmed=false,reference_confirmed=false;
    unsigned keys=0,dominated=0,final_keys=0,final_orders=0;
    std::uint64_t discovery_requests=0,comparison_requests=0,final_requests=0,audit_requests=0;
    std::vector<HybridStage> stages;
    std::vector<HybridTrial> trials;
    std::vector<HybridLook> looks;
    std::uint64_t final_budget=0;
    unsigned unresolved=0;
    bool budget_limited=false;
    std::uint64_t requests()const{return discovery_requests+comparison_requests+final_requests+audit_requests;}
};
HybridResult search_order_hybrid(const ContractOrderView&,OrderConfig,unsigned initial_worlds,std::uint64_t seed);
HybridResult search_order_hybrid_adaptive(const ContractOrderView&,OrderConfig,unsigned initial_worlds,std::uint64_t seed);
std::vector<OrderEvaluation> evaluate_orders(const ContractOrderView&,
    const std::vector<ContractOrder>&,unsigned worlds,std::uint64_t analysis_seed);
// Fixed-sample one-sided Hoeffding lower bound for paired score differences.
// The range must be a proved bound, not an observed range.
double paired_lower_bound(double mean,double lo,double hi,unsigned n,double alpha);
// Maurer-Pontil (2009), Theorem 4, applied to the negated bounded IID
// paired difference; variance uses n-1 denominator. n=1 uses Hoeffding.
double empirical_bernstein_lower(double mean,double variance,double lo,double hi,unsigned n,double alpha);
PairedScores paired_scores(const ContractOrderView&,ContractOrder challenger,ContractOrder fallback,unsigned n,std::uint64_t seed);
Confirmation confirm_orders(const ContractOrderView&,ContractOrder challenger,ContractOrder fallback,OrderConfig,std::uint64_t uniform_seed,std::uint64_t audit_seed,bool compare_levels=false);
}
