#pragma once
#include "pulya_ledger.hpp"
#include <optional>

namespace pref::pulya {
// A value-state transition layer. No I/O, clock, Android state or simulator.
// The surrounding transaction must persist the state and the actual deal
// history together; a token is a round ordinal WITHIN one identified pulya.
using Count=std::int64_t;
enum class Completion {TargetPoints, FixedDeals, Manual};
struct Agreement {
    Convention convention=Convention::Sochi;
    Completion completion=Completion::TargetPoints;
    Count limit=default_target; // points per player, deals, or exactly zero
};
inline void validate(const Agreement& a) {
    check_profile(a.convention);
    switch(a.completion) {
        case Completion::TargetPoints:
            if(a.limit<1||a.limit>max_target)throw std::invalid_argument("invalid target points");
            break;
        case Completion::FixedDeals:
            if(a.limit<1)throw std::invalid_argument("invalid deal limit");
            break;
        case Completion::Manual:
            if(a.limit!=0)throw std::invalid_argument("manual agreement has no limit");
            break;
        default: throw std::invalid_argument("unknown agreement");
    }
}
enum class Stop {None, Paused, SafetyLimit, AgreementReached, EarlyClosure};
struct DealToken {
    Count ordinal;
    int first;
    bool operator==(const DealToken&) const=default;
};
struct Session {
    Agreement agreement;
    Ledger ledger{};
    Count completed=0;
    std::optional<DealToken> in_flight;
    // Absolute completed-count ceiling for the CURRENT unattended run.
    // A restart / ordinary resume must preserve it. Only explicit start of a
    // new unattended run or switch to manual changes it.
    std::optional<Count> auto_until;
    Stop stop=Stop::None;
};
inline bool finished(Stop s) {
    return s==Stop::AgreementReached||s==Stop::EarlyClosure;
}
inline Count checked_count_add(Count a,Count b) {
    if(a<0||b<0||b>std::numeric_limits<Count>::max()-a)
        throw std::overflow_error("deal count overflow");
    return a+b;
}
inline bool agreement_reached(const Session& s) {
    validate(s.agreement);
    if(s.completed<0)throw std::invalid_argument("negative completed count");
    switch(s.agreement.completion) {
        case Completion::TargetPoints:
            return target_reached(s.agreement.convention,static_cast<int>(s.agreement.limit),s.ledger.pool);
        case Completion::FixedDeals: return s.completed>=s.agreement.limit;
        case Completion::Manual: return false;
        default: throw std::invalid_argument("unknown agreement");
    }
}
inline void validate(const Session& s) {
    validate(s.agreement);check_entry(s.ledger);
    if(s.completed<0)throw std::invalid_argument("negative completed count");
    if(s.completed==0&&(s.ledger.pool!=Triple{}||s.ledger.mountain!=Triple{}||s.ledger.whists!=Matrix{}))
        throw std::invalid_argument("ledger without completed deals");
    if(s.agreement.completion==Completion::FixedDeals&&s.completed>s.agreement.limit)
        throw std::invalid_argument("fixed deal limit exceeded");
    const bool reached=agreement_reached(s);
    if(reached!=(s.stop==Stop::AgreementReached))
        throw std::invalid_argument("agreement and stop state disagree");
    if(s.agreement.completion==Completion::TargetPoints&&s.agreement.convention!=Convention::Leningrad)
        for(int p:s.ledger.pool)if(p>s.agreement.limit)throw std::invalid_argument("individual pool target exceeded");
    // Only the terminal target-deal surplus may create a negative mountain.
    if(s.stop!=Stop::AgreementReached||s.agreement.completion!=Completion::TargetPoints||
        s.agreement.convention==Convention::Leningrad)
        for(int m:s.ledger.mountain)if(m<0)throw std::invalid_argument("negative open mountain");
    if(s.auto_until&&(*s.auto_until<=0||s.completed>*s.auto_until))
        throw std::invalid_argument("invalid unattended ceiling");
    const bool capped=s.auto_until&&s.completed==*s.auto_until;
    if(s.in_flight&&(finished(s.stop)||capped||s.in_flight->first<0||s.in_flight->first>2||
                    s.in_flight->ordinal!=checked_count_add(s.completed,1)))
        throw std::invalid_argument("invalid in-flight deal");
    switch(s.stop) {
        case Stop::None: case Stop::Paused:
            if(capped)throw std::invalid_argument("unattended ceiling already reached");
            break;
        case Stop::SafetyLimit:
            if(!capped||s.in_flight)throw std::invalid_argument("invalid safety suspension");
            break;
        case Stop::AgreementReached: case Stop::EarlyClosure:
            break;
        default: throw std::invalid_argument("unknown stop state");
    }
}
inline Session create(Agreement a) {
    Session s{a,{},0,std::nullopt,std::nullopt,Stop::None};
    validate(s);return s;
}
inline Session start_unattended(Session s,Count additional_deals) {
    validate(s);
    if(finished(s.stop))throw std::logic_error("pulya already closed");
    if(s.stop==Stop::None&&s.auto_until)throw std::logic_error("unattended run already armed");
    if(additional_deals<=0)throw std::invalid_argument("unattended run requires positive cap");
    s.auto_until=checked_count_add(s.completed,additional_deals);
    s.stop=Stop::None;validate(s);return s;
}
inline Session pause(Session s) {
    validate(s);
    if(s.stop!=Stop::None)throw std::logic_error("pulya is not active");
    s.stop=Stop::Paused;validate(s);return s;
}
inline Session resume(Session s) {
    validate(s);
    if(s.stop!=Stop::Paused)throw std::logic_error("ordinary resume requires pause; safety limit requires explicit new cap or manual");
    s.stop=Stop::None;validate(s);return s;
}
inline Session switch_to_manual(Session s) {
    validate(s);
    if(finished(s.stop))throw std::logic_error("pulya already closed");
    s.auto_until.reset();s.stop=Stop::None;validate(s);return s;
}
inline Session begin_deal(Session s,int first) {
    validate(s);
    if(s.stop!=Stop::None||s.in_flight)throw std::logic_error("cannot start another deal");
    if(first<0||first>2)throw std::invalid_argument("invalid first hand");
    s.in_flight=DealToken{checked_count_add(s.completed,1),first};validate(s);return s;
}
// A fixed-deal/manual agreement has no target-dependent transfers.
// Accept raw Leningrad mountain credit only if cumulative mountain stays valid.
inline Applied apply_without_target(const Ledger& before,const Ledger& raw) {
    check_entry(before);check_entry(raw);
    Applied a{before,raw,{},{}};
    for(int i=0;i<3;i++) {
        if(before.mountain[i]<0)throw std::invalid_argument("invalid open mountain");
        a.after.pool[i]=checked_int(std::int64_t{before.pool[i]}+raw.pool[i]);
        a.after.mountain[i]=checked_int(std::int64_t{before.mountain[i]}+raw.mountain[i]);
        if(a.after.mountain[i]<0)throw std::invalid_argument("negative open mountain");
        for(int j=0;j<3;j++)
            a.after.whists[i][j]=checked_int(std::int64_t{before.whists[i][j]}+raw.whists[i][j]);
    }
    return a;
}
struct Committed {
    Session after;
    Applied applied; // persist raw separately with the actual completed deal
};
// The event is a terminal engine settlement, never a partial trick or bid.
// The caller must enforce terminal engine state and serialize transactions.
// Stale/duplicate ordinals are rejected (no second ledger application).
inline Committed commit_deal(Session s,DealToken token,const Ledger& raw) {
    validate(s);
    if(s.stop!=Stop::None||!s.in_flight||*s.in_flight!=token)
        throw std::logic_error("no matching active deal to commit");
    auto a=s.agreement.completion==Completion::TargetPoints?
        apply_target_deal(s.agreement.convention,static_cast<int>(s.agreement.limit),token.first,s.ledger,raw):
        apply_without_target(s.ledger,raw);
    s.ledger=a.after;
    s.completed=token.ordinal;
    s.in_flight.reset();
    // Legitimate agreed completion wins when both thresholds are met.
    if(agreement_reached(s))s.stop=Stop::AgreementReached;
    else if(s.auto_until&&s.completed==*s.auto_until)s.stop=Stop::SafetyLimit;
    validate(s);return {s,a};
}
inline Session close_early(Session s,bool confirmed) {
    validate(s);
    if(!confirmed)return s;
    if(finished(s.stop)||s.in_flight)throw std::logic_error("early closure requires open pulya at committed boundary");
    s.stop=Stop::EarlyClosure;validate(s);return s;
}
inline std::optional<Result> final_result(const Session& s) {
    validate(s);
    if(!finished(s.stop))return std::nullopt;
    return calculate(s.agreement.convention,s.ledger);
}
}
