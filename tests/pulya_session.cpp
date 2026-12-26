#include "pulya_session.hpp"
#include <iostream>

using namespace pref::pulya;
using C=Convention;
using M=Completion;
using S=Stop;
namespace c=pref::competitive;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<typename F> void rejects(F f,const char* why){
    try{f();}catch(const std::logic_error&){return;}catch(const std::overflow_error&){return;}
    throw std::runtime_error(why);
}
Ledger e(Triple p,Triple m={},Matrix w={}){return {p,m,w};}
bool same(const Ledger& a,const Ledger& b){return a.pool==b.pool&&a.mountain==b.mountain&&a.whists==b.whists;}
Session award(Session s,const Ledger& raw,int first=0){
    s=begin_deal(s,first);
    auto token=*s.in_flight;
    return commit_deal(s,token,raw).after;
}
void score(const Session& s){
    auto r=final_result(s);
    require(r.has_value(),"completed score missing");
    require(r->total3==calculate(s.agreement.convention,s.ledger).total3,"wrong final score");
    require(std::accumulate(r->total3.begin(),r->total3.end(),std::int64_t{0})==0,"final score not zero sum");
}
int main(){
    // Concrete counterexamples: same award under target and non-target agreements.
    for(auto profile:{C::Sochi,C::Rostov,C::Leningrad}){
        auto t=award(create({profile,M::TargetPoints,2}),e({4,0,0}));
        auto f=award(create({profile,M::FixedDeals,2}),e({4,0,0}));
        auto m=award(create({profile,M::Manual,0}),e({4,0,0}));
        require(f.ledger.pool==Triple{4,0,0}&&f.ledger.whists==Matrix{},"fixed used target transfers");
        require(same(f.ledger,m.ledger),"manual and fixed raw ledgers differ");
        if(profile==C::Leningrad)require(t.ledger.pool==Triple{4,0,0}&&t.ledger.whists==Matrix{},"aggregate target changed raw award");
        else require(t.ledger.pool==Triple{2,2,0}&&t.ledger.whists[0][1]==20,"target help missing");
        auto closed=award(f,e({0,0,2},{1,0,0}));
        require(closed.stop==S::AgreementReached&&closed.completed==2,"fixed closure");
        score(closed);
        rejects([&]{begin_deal(closed,0);},"closed session started");
        rejects([&]{start_unattended(closed,1);},"closed session restarted automatically");
        rejects([&]{switch_to_manual(closed);},"closed session reopened manually");
        require(!final_result(f)&&!final_result(m),"interim final result");
    }
    // A real terminal surplus and cap hit on the same committed boundary.
    for(auto profile:{C::Sochi,C::Rostov,C::Leningrad}){
        auto t=start_unattended(create({profile,M::TargetPoints,2}),1);
        t=award(t,e({8,0,0}));
        require(t.stop==S::AgreementReached&&t.completed==1,"target closure lost to safety cap");
        if(profile==C::Leningrad)require(t.ledger.pool==Triple{8,0,0},"aggregate overshoot lost");
        else require(t.ledger.pool==Triple{2,2,2}&&t.ledger.mountain[0]==-2,"terminal surplus lost");
        score(t);
        auto no_progress=award(start_unattended(create({profile,M::TargetPoints,2}),1),e({}));
        require(no_progress.stop==S::SafetyLimit&&!final_result(no_progress),"no-point deal failed to count toward cap");
    }
    // Complete actual deal-settlement kinds, rather than counting only played contracts.
    for(auto profile:{C::Sochi,C::Rostov,C::Leningrad}){
        auto s=create({profile,M::FixedDeals,4});
        s=award(s,c::settlement(0,c::rank(6,0),6,{6,2,2},true,profile),0);
        require(s.completed==1,"played contract missing");
        s=award(s,c::settlement(1,c::misere_bid,0,{5,0,5},true,profile),1);
        require(s.completed==2,"misere missing");
        c::Raspas r;r.convention=profile;r.tricks={0,5,5};
        s=award(s,c::raspas_settlement(r,0,s.ledger.mountain),2);
        require(s.completed==3,"passout missing");
        s=award(s,c::settlement(2,c::rank(6,0),0,{},false,profile),0);
        require(s.completed==4&&s.stop==S::AgreementReached,"unplayed contract missing");
        score(s);
    }
    // Actual Leningrad negative mountain credit works in no-target agreement.
    auto credit=award(create({C::Leningrad,M::Manual,0}),e({0,0,0},{3,0,0}));
    c::Raspas r;r.convention=C::Leningrad;r.tricks={0,5,5};
    credit=award(credit,c::raspas_settlement(r,1,credit.ledger.mountain));
    require(credit.ledger.mountain==Triple{0,20,20}&&credit.ledger.pool==Triple{1,0,0},"raw mountain credit");
    // Pure state transitions have no half-commit, and a duplicate or wrong
    // callback cannot settle a different ordinal even with identical cards.
    auto s=begin_deal(create({C::Sochi,M::Manual,0}),2);
    auto id=*s.in_flight;
    auto paused=pause(s);
    require(paused.in_flight==s.in_flight&&paused.completed==0&&same(paused.ledger,s.ledger),"pause lost pending deal");
    rejects([&]{begin_deal(s,1);},"second in-flight deal");
    rejects([&]{commit_deal(paused,id,e({2,0,0}));},"commit while suspended");
    rejects([&]{close_early(s,true);},"closed during deal");
    require(close_early(s,false).in_flight==s.in_flight,"cancel lost in-flight deal");
    rejects([&]{commit_deal(s,{id.ordinal,0},e({2,0,0}));},"wrong first hand");
    rejects([&]{commit_deal(s,{id.ordinal+1,id.first},e({2,0,0}));},"wrong ordinal");
    rejects([&]{commit_deal(s,id,e({-1,0,0}));},"negative award accepted");
    rejects([&]{commit_deal(s,id,e({0,0,0},{-1,0,0}));},"negative mountain accepted");
    auto committed=commit_deal(resume(paused),id,e({2,0,0}));
    require(!committed.after.in_flight&&committed.after.completed==1&&same(committed.applied.after,committed.after.ledger),"commit record");
    require(s.completed==0&&s.in_flight==id&&s.ledger.pool==Triple{},"transition mutated input");
    rejects([&]{commit_deal(committed.after,id,e({2,0,0}));},"duplicate commit");
    auto next=begin_deal(committed.after,2);
    rejects([&]{commit_deal(next,id,e({2,0,0}));},"stale commit applied to next deal");
    auto cancelled=close_early(committed.after,false);
    require(cancelled.stop==S::None&&!final_result(cancelled),"cancel closed session");
    auto early=close_early(pause(committed.after),true);
    require(early.stop==S::EarlyClosure&&same(early.ledger,committed.after.ledger),"early closure modified history");
    score(early);
    rejects([&]{close_early(early,true);},"closed twice");

    // Safety budget begins at the current completed count, not at pulya creation.
    s=award(create({C::Rostov,M::Manual,0}),e({1,0,0}));
    s=start_unattended(begin_deal(s,1),2);
    require(s.auto_until==3&&s.in_flight->ordinal==2,"cap anchor ignored prior manual deal");
    rejects([&]{start_unattended(s,2);},"armed run silently rearmed");
    auto interrupted=pause(s);
    require(interrupted.auto_until==s.auto_until&&interrupted.in_flight==s.in_flight,"pause reset cap");
    s=commit_deal(resume(interrupted),*s.in_flight,e({0,1,0})).after;
    s=award(s,e({0,0,0}));
    require(s.stop==S::SafetyLimit&&s.completed==3&&!final_result(s),"safety stop misclassified");
    rejects([&]{resume(s);},"ordinary resume bypassed cap");
    rejects([&]{begin_deal(s,0);},"deal started past cap");
    rejects([&]{start_unattended(s,0);},"zero cap");
    auto extended=start_unattended(s,1);
    require(extended.completed==3&&extended.auto_until==4,"cap extension lost history");
    extended=award(extended,e({0,0,0}));
    require(extended.stop==S::SafetyLimit&&extended.completed==4,"extended cap wrong");
    auto manual=switch_to_manual(extended);
    require(!manual.auto_until&&manual.completed==4&&manual.stop==S::None,"manual switch lost history");
    manual=award(manual,e({0,0,0}));
    require(manual.completed==5&&manual.stop==S::None,"manual cap not cleared");
    score(close_early(s,true));

    // Independent closed-form boundary oracle over a matrix of convention,
    // target/fixed/manual agreement, requested limits and caps. The synthetic
    // simultaneous award increments every pool by 1, hence all conventions
    // should genuinely complete exactly at n for target or fixed.
    int scenarios=0,awards=0,ties=0,suspensions=0,agreements=0,manual_pauses=0;
    for(auto profile:{C::Sochi,C::Rostov,C::Leningrad})
    for(auto mode:{M::TargetPoints,M::FixedDeals,M::Manual})
    for(int n=1;n<=12;n++)for(int cap=1;cap<=15;cap++){
        if(mode==M::Manual&&n!=1)continue; // do not count identical manual scenarios repeatedly
        auto run=start_unattended(create({profile,mode,mode==M::Manual?0:n}),cap);
        const int boundary=mode==M::Manual?cap:std::min(n,cap);
        const S expected=mode!=M::Manual&&n<=cap?S::AgreementReached:S::SafetyLimit;
        if(mode!=M::Manual&&n==cap)++ties;
        for(int i=1;i<=boundary;i++){
            run=begin_deal(run,i%3);
            require(run.completed==i-1&&run.stop==S::None&&!final_result(run),"stopped before completed deal");
            const auto flight=*run.in_flight;
            if(i%2==1){
                auto p=pause(run);
                require(p.auto_until==cap&&p.in_flight==flight,"pause changed ceiling or pending deal");
                run=resume(p);++manual_pauses;
            }
            run=commit_deal(run,flight,e({1,1,1})).after;
            ++awards;
            require(run.completed==i&&run.ledger.pool==Triple{i,i,i},"boundary count or ledger mismatch");
            require(run.stop==(i==boundary?expected:S::None),"incorrect boundary stop or precedence");
            require(final_result(run).has_value()==(i==boundary&&expected==S::AgreementReached),"incorrect final result visibility");
            rejects([&]{commit_deal(run,flight,e({1,1,1}));},"duplicate terminal callback");
        }
        if(expected==S::AgreementReached){++agreements;score(run);}
        else{++suspensions;require(run.stop==S::SafetyLimit,"not suspended");}
        ++scenarios;
    }
    // Reject malformed or overflowed state rather than wrapping counters.
    rejects([]{create({C::Sochi,M::FixedDeals,0});},"zero agreed deals");
    rejects([]{create({C::Sochi,M::TargetPoints,max_target+1LL});},"invalid target");
    rejects([]{create({C::Sochi,M::Manual,1});},"manual hidden limit");
    rejects([]{create({static_cast<C>(99),M::Manual,0});},"unknown convention");
    rejects([]{create({C::Sochi,static_cast<M>(99),0});},"unknown agreement");
    rejects([]{auto b=create({C::Sochi,M::Manual,0});b.completed=std::numeric_limits<Count>::max();begin_deal(b,0);},"ordinal overflow");
    rejects([]{auto b=create({C::Sochi,M::Manual,0});b.completed=1;start_unattended(b,std::numeric_limits<Count>::max());},"cap overflow");
    rejects([]{auto b=create({C::Sochi,M::Manual,0});b.completed=1;b.ledger.pool[0]=INT32_MAX;award(b,e({1,0,0}));},"ledger overflow");
    rejects([]{auto b=create({C::Sochi,M::Manual,0});b.stop=S::SafetyLimit;validate(b);},"impossible safety state");
    rejects([]{auto b=create({C::Sochi,M::TargetPoints,1});b.completed=1;b.ledger.pool={1,1,1};validate(b);},"completed target marked active");
    rejects([]{auto b=create({C::Sochi,M::Manual,0});b.in_flight=DealToken{2,0};validate(b);},"wrong in-flight ordinal");
    rejects([]{auto b=create({C::Sochi,M::Manual,0});b.ledger.pool[0]=1;validate(b);},"ledger without history");
    std::cout<<"Pulya lifecycle: "<<scenarios<<" boundary scenarios, "<<awards<<" committed awards, "
             <<ties<<" simultaneous limits, "<<agreements<<" completions, "<<suspensions<<" safety suspensions, "
             <<manual_pauses<<" pause/resume cycles; fixed cases and invalid transitions passed\n";
}
