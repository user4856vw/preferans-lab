#include "experiment.hpp"
#include <chrono>
#include <condition_variable>
#include <functional>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace {
struct Stop {};
using Clock=std::chrono::steady_clock;
using Work=std::function<void(const std::function<void()>&)>;
void fault(const char* label,unsigned target,const Work& work) {
    std::mutex guard;
    std::condition_variable exchange;
    bool at_boundary=false,requested=false,cancelled=false,complete=false;
    unsigned polls=0;
    auto initial=Clock::now();
    auto nanos=[&]{return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-initial).count();};
    std::int64_t progress=0,request=0,ack=0;
    std::jthread controller([&]{
        std::unique_lock lock(guard);
        if (!exchange.wait_for(lock,std::chrono::seconds(2),[&]{return at_boundary||complete;})) return;
        if (at_boundary) {request=nanos();requested=true;exchange.notify_one();}
    });
    try {
        work([&]{
            ++polls;
            if(polls!=target)return;
            std::unique_lock lock(guard);
            progress=nanos();
            at_boundary=true;
            exchange.notify_one();
            if(!exchange.wait_for(lock,std::chrono::seconds(2),[&]{return requested;}))
                throw std::runtime_error("controlled cancellation request timed out");
            throw Stop{};
        });
    } catch (Stop) {ack=nanos();cancelled=true;}
    {
        std::lock_guard lock(guard);
        complete=true;
    }
    exchange.notify_one();
    controller.join();
    if(!cancelled || polls!=target || progress>request || request>ack)throw std::runtime_error(label);
    std::cout << "{\"component\":\"" << label << "\",\"polls\":" << polls << ",\"progress_ns\":" << progress
              << ",\"request_ns\":" << request << ",\"ack_ns\":" << ack << ",\"joined_ns\":" << nanos() << "}\n";
}
}
int main() {
    using namespace pref;
    ExperimentConfig config{10000,1024,10,70201,4,true,ExperimentSampling::Uniform,"voting@1",
                            "expected-tricks@1","voting@1",913};
    ExperimentConfig one=config;
    one.deals=1;
    auto position=experiment_tasks(one).at(0).position;
    auto view=experiment_observation(position,~Mask{0},{});
    fault("deal-preparation",64,[&](const auto& check){experiment_tasks(config,check);});
    fault("feasible-allocation-counting",5,[&](const auto& check){PreparedSampler(view,check);});
    fault("rank-selection",359,[&](const auto& check){experiment_ranks(42678636,config.budget,141,check);});
    fault("candidate-move-evaluation",2,[&](const auto& check){evaluate_interruptible(position,check);});
    fault("inside-exact-solver",8,[&](const auto& check){evaluate_interruptible(position,check);});
    fault("unfinished-deal-record",4096,[&](const auto& check){experiment_deal(one,experiment_tasks(one).at(0),0,check);});
    auto values=evaluate(position);
    auto control=evaluate_uncached(position);
    if(values.size()!=control.size())return 1;
    for(unsigned i=0;i<values.size();++i)
        if(values[i].card!=control[i].card || values[i].tricks!=control[i].tricks)return 1;
    return 0;
}
