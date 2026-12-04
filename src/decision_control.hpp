#pragma once
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <stdexcept>
namespace pref {
// Observational control only. No timing, progress or cancellation state
// is consulted by the strategic objective or random-number generator.
enum class DecisionPhase:unsigned {idle=0,worlds=1,prepare=2,discovery=3,comparison=4,confirmation=5,audit=6};
struct DecisionCancelled:std::runtime_error{DecisionCancelled():std::runtime_error("decision cancelled"){}};
class DecisionControl {
    std::atomic<bool> cancelled_{false};
    // Single writer (solver thread), any number of readers. A consistent
    // phase/count/total snapshot in one atomic word; 28 bits per count.
    // 330 keys * 184756 worlds < 2^28. Zero total = unknown, NOT zero work.
    std::atomic<std::uint64_t> progress_{0};
public:
    void cancel() noexcept{cancelled_.store(true,std::memory_order_relaxed);}
    void check() const{if(cancelled_.load(std::memory_order_relaxed))throw DecisionCancelled();}
    static constexpr std::uint64_t mask=(1ULL<<28)-1;
    std::uint64_t progress()const noexcept{return progress_.load(std::memory_order_relaxed);}
    void phase(DecisionPhase p,unsigned total=0){
        check();progress_.store((std::uint64_t(p)<<56)|std::min<std::uint64_t>(total,mask),std::memory_order_relaxed);
    }
    void advance(unsigned count=1){
        check();auto x=progress();auto done=std::min(mask,((x>>28)&mask)+count);
        progress_.store((x&~(mask<<28))|(done<<28),std::memory_order_relaxed);
    }
};
inline thread_local DecisionControl* decision_control=nullptr;
class DecisionScope{
    DecisionControl* previous;
public:
    explicit DecisionScope(DecisionControl& c):previous(decision_control){decision_control=&c;}
    ~DecisionScope(){decision_control=previous;}
    DecisionScope(const DecisionScope&)=delete;DecisionScope& operator=(const DecisionScope&)=delete;
};
inline void decision_checkpoint(){if(decision_control)decision_control->check();}
inline void decision_phase(DecisionPhase p,unsigned total=0){if(decision_control)decision_control->phase(p,total);}
inline void decision_advance(unsigned n=1){if(decision_control)decision_control->advance(n);}
}
