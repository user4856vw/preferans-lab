#include "decision_control.hpp"
#include "contract_order.hpp"
#include "training.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <future>
using namespace pref;using namespace pref::competitive;
void check(bool x,const char* s){if(!x)throw std::runtime_error(s);}
int main(){
    DecisionControl a;
    {DecisionScope scope(a);decision_phase(DecisionPhase::worlds,7);decision_advance(3);
     check((a.progress()>>56)==1&&((a.progress()>>28)&DecisionControl::mask)==3&&(a.progress()&DecisionControl::mask)==7,"progress snapshot");
     a.cancel();bool stopped=false;try{decision_checkpoint();}catch(const DecisionCancelled&){stopped=true;}check(stopped,"pre-cancel ignored");}
    check(decision_control==nullptr,"scope leak");
    auto d=table_deal(202612050501ULL,0);Auction au(0);au.say(0);au.say(pass);au.say(pass);
    ContractOrderView v{d.hands[0]|d.talon,au,Convention::Sochi};
    OrderConfig small{4,16,.05,1,8,16,32};
    auto baseline=search_order_hybrid_adaptive(v,small,4,42);
    DecisionControl b;
    {DecisionScope scope(b);auto same=search_order_hybrid_adaptive(v,small,4,42);
     check(same.chosen==baseline.chosen&&same.requests()==baseline.requests()&&same.confirmed==baseline.confirmed,"control changed strategy");}
    DecisionControl c;c.cancel();
    {DecisionScope scope(c);bool stopped=false;try{search_order_hybrid_adaptive(v,small,4,42);}catch(const DecisionCancelled&){stopped=true;}check(stopped,"pre-cancel hybrid");}
    // Cancel a live full hybrid, independent of exact outcome. No timeout
    // on a single native solve promised; CI cap catches deadlock.
    DecisionControl live;std::promise<bool> done;auto f=done.get_future();
    auto start=std::chrono::steady_clock::now();
    std::thread t([&]{try{DecisionScope scope(live);search_order_hybrid_adaptive(v,{32,512,.05,4,128,512,2048},4,43);done.set_value(false);}
        catch(const DecisionCancelled&){done.set_value(true);}catch(...){done.set_exception(std::current_exception());}});
    while((live.progress()>>56)<unsigned(DecisionPhase::discovery)&&f.wait_for(std::chrono::milliseconds(1))!=std::future_status::ready&&std::chrono::steady_clock::now()-start<std::chrono::seconds(10)){}
    auto before=live.progress();auto cancel_at=std::chrono::steady_clock::now();live.cancel();t.join();
    check(f.get(),"live hybrid did not cancel");
    std::cout<<"LIVE_CANCEL phase="<<(before>>56)<<" ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-cancel_at).count()<<"\n";
    check(decision_control==nullptr,"worker scope leaked");std::cout<<"DECISION_CONTROL_PASS\n";
}
