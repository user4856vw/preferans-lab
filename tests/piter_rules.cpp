#include "piter_rules.hpp"
#include <iostream>
#include <numeric>
using namespace pref::piter;
void ck(bool b,const char* why){if(!b)throw std::runtime_error(why);}
Deal pass(std::array<int,4> t){Deal d;d.tricks=t;return d;}
Deal ordinary(int dec,int level,int t,unsigned whist,std::array<int,4> distribution){
    Deal d{DealKind::Ordinary,dec,level,true,false,whist,distribution};
    ck(d.tricks[dec]==t,"fixture");return d;
}
Deal unwhisted(int dec,int level){return {DealKind::Ordinary,dec,level,false,false,0,{}};}
Deal misere(int dec,std::array<int,4> t){return {DealKind::Misere,dec,0,true,false,0,t};}
template<class F> void rejects(F f){bool caught=false;try{f();}catch(const std::invalid_argument&){caught=true;}ck(caught,"expected rejection");}
int main(){
    unsigned cases=0;
    // p52: table of made games, whist price, declarer undertrick and
    // whister liability, checked independently from literal source values.
    const std::array<int,5> pool{2,4,6,8,10},stake{4,8,12,16,20};
    for(auto kind:{Kind::Leningradka,Kind::Piter,Kind::HardPiter,Kind::Skak}){
        Rules r;r.kind=kind;
        for(int level=6;level<=10;++level){
            int k=level-6;
            auto made=deal_delta(r,{},3,ordinary(0,level,level,2,{level,10-level,0,0}));
            ck(made.pool[0]==pool[k]&&made.mountain[0]==0,"made price p52");
            ck(made.whists[1][0]==unit*stake[k]*(10-level),"whist price p52");
            auto down=deal_delta(r,{},3,ordinary(0,level,level-1,2,{level-1,11-level,0,0}));
            ck(down.pool[0]==0&&down.mountain[0]==stake[k],"undertrick p52");
            ck(down.whists[3][0]==unit*stake[k]*(kind==Kind::Skak?2:1),"dealer inferred consolation");
            auto ten=deal_delta(r,{},3,ordinary(0,level,10,2,{10,0,0,0}));
            int norm=level==6?4:level==7?2:1;
            ck(ten.mountain[1]==pool[k]*norm,"whister liability p52");
            ++cases;
        }
        auto clean=deal_delta(r,{},3,misere(0,{0,5,5,0}));ck(clean.pool[0]==10,"clean misere p52");
        auto failed=deal_delta(r,{},3,misere(0,{4,3,3,0}));ck(failed.mountain[0]==80,"misere per trick p52");
    }
    // p53-54 progression, actual played success vs failures and
    // unwhisted awards, with alternative configurable reset rules.
    for(auto kind:{Kind::Leningradka,Kind::Piter,Kind::HardPiter,Kind::Skak}){
        Rules r;r.kind=kind;RaspasState s{};
        const int expected=kind==Kind::HardPiter?8:6;
        s=transition(r,s,3,pass({2,4,2,2}));
        ck(s.active&&s.price==4,"first escalation");
        ck(s.floor(r)==(kind==Kind::Leningradka?6:7),"auction floor");
        for(int j=0;j<4;++j){
            s=transition(r,s,3,pass({2,4,2,2}));ck(s.price==expected,"cap");
        }
        int floor=s.floor(r);
        for(int level=floor;level<=10;++level){
            auto made=ordinary(0,level,level,2,{level,10-level,0,0});
            ck(!transition(r,s,3,made).active,"higher played contract exits");
            auto down=ordinary(0,level,level-1,2,{level-1,11-level,0,0});
            ck(transition(r,s,3,down)==s,"failure does not exit");
            ck(transition(r,s,3,unwhisted(0,level))==s,"unwhisted does not exit");
            Rules alt=r;alt.exit_requires_success=false;ck(!transition(alt,s,3,down).active,"configured failure exit");
            alt=r;alt.exit_requires_whist=false;ck(!transition(alt,s,3,unwhisted(0,level)).active,"configured unwhisted exit");
            ++cases;
        }
        if(floor>6)rejects([&]{transition(r,s,3,unwhisted(0,floor-1));});
    }
    Rules p; p.kind=Kind::Piter;
    RaspasState active{true,false,false,4};
    // Historical Kaplun software regression, p53: both 7 and 8 reset,
    // notwithstanding suit or whether the auction started at seven.
    ck(!transition(p,active,3,ordinary(0,7,7,2,{7,3,0,0})).active,"KAP-RULE-001");
    ck(!transition(p,active,3,ordinary(0,8,8,2,{8,2,0,0})).active,"KAP-RULE-002");
    // p54 maximum zero-trick gain; exactly one zero, dealer takes two.
    RaspasState six{true,false,false,6};
    auto four=deal_delta(p,six,3,pass({0,4,4,2}));
    ck(final_scores(four,4)[0]==240*unit,"p54 four participants +240");
    Rules three=p;three.participants=3;
    auto tri=deal_delta(three,six,2,pass({0,4,6,0}));
    ck(final_scores(tri,3)[0]==280*unit,"p54 three participants +280");
    Rules credit=p;credit.zero=ZeroCredit::MountainThenPool;
    auto z=deal_delta(credit,six,3,pass({0,4,4,2}),{8,0,0,0});
    ck(z.pool[0]==2&&z.mountain[0]==-8,"alternative credit");
    Rules sk;sk.kind=Kind::Skak;
    // p58 failed contract examples, sole whister / gentleman split.
    auto a=deal_delta(sk,{},3,ordinary(0,6,5,2,{5,3,2,0}));
    ck(a.whists[1][0]==28*unit&&a.whists[2][0]==28*unit&&a.whists[3][0]==8*unit,"p58 six down one");
    auto b=deal_delta(sk,{},3,ordinary(0,7,5,2,{5,3,2,0}));
    ck(b.whists[1][0]==72*unit&&b.whists[2][0]==72*unit&&b.whists[3][0]==32*unit,"p58 seven down two");
    ck(a.mountain[0]==4&&b.mountain[0]==16,"only whist entries doubled");
    for(int under=1;under<=10;++under){
        auto m=misere(0,{under,10-under,0,0});
        auto s=transition(sk,{},3,m);
        ck(s.active&&s.special&&s.price==2*std::min(under,3)&&s.floor(sk)==7,"p58 failed misere");
    }
    for(int level:{9,10})for(int under=1;under<=level;++under){
        auto d=ordinary(0,level,level-under,2,{level-under,10-level+under,0,0});
        ck(!transition(sk,{},3,d).active,"ordinary failure not a misere overcall");
        d.overcalled_misere=true;auto s=transition(sk,{},3,d);
        ck(s.special&&s.price==2*std::min(under,3)&&s.floor(sk)==7,"p58 actual overcall");
    }
    auto m=misere(0,{1,9,0,0});
    ck(transition(sk,six,3,m).price==2,"replace special state");
    Rules max=sk;max.special_failure=SpecialFailure::Maximum;
    ck(transition(max,six,3,m).price==6,"configured maximum");
    // p59-p61 private/overall prize transfers. All nonempty winner masks,
    // exact rational share, zero-sum; independent net formula.
    Whists w{};prize(w,4,1,300,Tie::Share,0);prize(w,4,2,200,Tie::Share,0);
    ck(net_whists(w,4)==Points{700*unit,300*unit,-500*unit,-500*unit},"p59 separate winners");
    w={};prize(w,4,1,500,Tie::Share,0);
    ck(net_whists(w,4)==Points{1500*unit,-500*unit,-500*unit,-500*unit},"p59 duplet");
    for(int bonus:{100,130,150,200,300})for(unsigned mask=1;mask<16;++mask){
        w={};prize(w,4,mask,bonus,Tie::Share,0);auto n=net_whists(w,4);int k=std::popcount(mask);
        for(int i=0;i<4;++i)ck(n[i]==((mask&(1u<<i))?I(4-k)*bonus*unit/k:-I(bonus)*unit),"tie net formula");
        ck(std::accumulate(n.begin(),n.end(),I(0))==0,"tie zero sum");
        ++cases;
    }
    w={};prize(w,4,7,200,Tie::Share,0);
    ck(w[0][3]==800&&w[1][3]==800&&w[2][3]==800,"three-way exact 66 2/3");
    w={};prize(w,4,5,300,Tie::Clockwise,1);ck(net_whists(w,4)[2]==900*unit,"alternative clockwise");
    // p62 published aggregate balances, not a reconstruction of every
    // handwritten entry. Construct a net-equivalent whist matrix.
    Ledger example;example.pool={64,44,30,58};example.mountain={142,216,92,190};
    example.whists[0][1]=1332*unit;example.whists[0][2]=240*unit;example.whists[0][3]=628*unit;
    ck(final_scores(example,4)==Points{2680*unit,-1992*unit,60*unit,-748*unit},"p62 final scores");
    // p57-60 entire synthetic four-semester state-machine replay.
    // Small configurable target deliberately forces an early lock in
    // raspas; threshold is not a request to stop immediately.
    sk.target=2;SkakSession session(sk,0);
    for(int semester=0;semester<4;++semester){
        ck(session.dealer()==semester&&session.state().compulsory,"rotating semester opener");
        ck(session.current()==Ledger{}&&session.pool_winners()==0,"semester reset");
        auto previous=session.state();
        int hero=(semester+1)%4,other=(semester+2)%4,last=(semester+3)%4;
        rejects([&]{session.apply(unwhisted(hero,7));});
        ck(session.current()==Ledger{}&&session.state()==previous,"invalid summary atomic");
        std::array<int,4> tricks{};tricks[semester]=2;tricks[other]=4;tricks[last]=4;
        session.apply(pass(tricks));
        ck(session.pool_winners()==(1u<<hero)&&session.state().active,"pool winner locked in raspas");
        ck(session.semesters().size()==unsigned(semester),"defer closure");
        // Next dealer = hero. Another player overtakes pool winner on
        // successful misere; no whist, no exit.
        int dealer=session.dealer();ck(dealer==hero,"deal rotation");
        tricks={};tricks[semester]=5;tricks[last]=5;
        session.apply(misere(other,tricks));
        ck(session.current().pool[other]==10&&session.pool_winners()==(1u<<hero),"winner immutable");
        ck(session.state().active,"misere no exit");
        dealer=session.dealer();ck(dealer==other,"deal rotation after misere");
        // A played seven ends the passout state and closes the semester.
        tricks={};tricks[last]=7;tricks[hero]=3;
        session.apply(ordinary(last,7,7,1u<<hero,tricks));
        ck(session.semesters().size()==unsigned(semester+1),"semester closed once");
        ck(session.semesters().back().pool_winners==(1u<<hero),"historical lock preserved");
        ck(session.semesters().back().first_dealer==semester,"first dealer archived");
    }
    ck(session.finished(),"four semesters");auto scores=session.scores();
    ck(std::accumulate(scores.begin(),scores.end(),I(0))==0,"full session zero sum");
    auto frozen=session.total();rejects([&]{session.apply(pass({2,4,2,2}));});ck(session.total()==frozen,"no double settlement");
    // Simultaneous crossing inferred tie vs explicit clockwise alternative.
    Rules tied=sk;SkakSession ts(tied,3);ts.apply(pass({0,0,8,2}));
    ck(ts.pool_winners()==3,"share simultaneous first crossings");
    tied.crossing_tie=Tie::Clockwise;SkakSession tc(tied,3);tc.apply(pass({0,0,8,2}));
    ck(tc.pool_winners()==1,"clockwise simultaneous crossings");
    std::cout<<"Kaplun p52-62 accounting and state fixtures PASS; matrix cases="<<cases<<"\n";
}
