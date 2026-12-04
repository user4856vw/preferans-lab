#include "contract_order.hpp"
#include <iostream>
#include <numeric>
#include <chrono>
#include <type_traits>
#include <set>
#include <cmath>
#include <iomanip>
using namespace pref;
using namespace pref::competitive;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
Mask cards(std::initializer_list<const char*> names){
    Mask m=0;for(auto s:names){auto u=std::string("SHDC").find(s[0]),r=std::string("AKQJT987").find(s[1]);check(u<4&&r<8,"card");auto b=bit(8*u+r);check(!(m&b),"duplicate");m|=b;}return m;
}
Auction auction(int first,int owner,int minimum=0){
    Auction a(first,minimum);while(a.turn!=owner)a.say(pass);a.say(minimum);while(!a.finished)a.say(pass);return a;
}
Position position(const ContractOrderView& v,ContractOrder o,Mask w){
    Position p;p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=mode(o.bid);p.hand[p.declarer]=v.twelve&~o.discard;
    p.hand[(p.declarer+1)%3]=w;p.hand[(p.declarer+2)%3]=~v.twelve&~w;validate(p);return p;
}
// Independent verification of the certificate at each actual trick, against
// every legal defensive reply. Memoization by remaining hands and table
// reduces repetition, without choosing an optimal defensive policy.
using Seen=std::set<std::array<Mask,6>>;
void verify_path(Position p,const std::vector<int>& seq,unsigned i,Seen& seen,std::uint64_t& nodes){
    if(i==seq.size())return;
    std::array<Mask,6> key{p.hand[0],p.hand[1],p.hand[2],Mask(i),Mask(p.leader),0};
    for(auto c:p.table)key[5]=key[5]*33+Mask(c+1);
    if(!seen.insert(key).second)return;
    ++nodes;Mask m=legal(p);
    if(p.next()==p.declarer){check(p.table.empty()&&(m&bit(seq[i])),"certificate illegal lead");m=bit(seq[i]);}
    for(;m;m&=m-1){
        auto [q,g]=play(p,std::countr_zero(m));
        bool complete=p.table.size()==2;
        if(complete)check(g==1&&q.leader==p.declarer,"certificate loses trick");
        verify_path(q,seq,i+complete,seen,nodes);
    }
}
std::vector<Mask> allocations(Mask twelve){
    std::vector<int> c;for(Mask m=~twelve;m;m&=m-1)c.push_back(std::countr_zero(m));
    std::vector<Mask> w;
    for(unsigned bits=0;bits<(1u<<20);++bits)if(std::popcount(bits)==10){
        Mask h=0;for(int i=0;i<20;++i)if(bits&(1u<<i))h|=bit(c[i]);w.push_back(h);}
    return w;
}
void verify_search(const ContractOrderView& v,const OrderSearch& r){
    unsigned n=0;for(int b=0;b<=last_bid;++b)n+=v.auction.contract_allowed(b);
    check(r.legal_orders==66*n&&r.equivalence_orders<=r.legal_orders&&r.dominated_orders<=r.equivalence_orders,"candidate coverage");
    for(auto o:{r.chosen,r.fallback,r.baseline,r.challenger})
        check(v.auction.contract_allowed(o.bid)&&std::popcount(o.discard)==2&&!(o.discard&~v.twelve),"illegal order");
    check(r.chosen_lower==cash_certificate(v,r.chosen).lower(),"selected certificate");
    if(r.confirmed)check(r.confirmation_lcb3>0&&r.chosen==r.challenger&&r.confirmation.accepted&&!r.confirmation.level_veto,"confirmation contract");
    if(r.confirmation.audit_worlds){
        auto& c=r.confirmation;unsigned pop=0,n=0;double mean=0,down=0;
        for(auto s:c.strata){pop+=s.population;n+=s.n;
            check(s.n&&s.n<=s.population&&s.scores.n==s.n,"audit sample count");
            mean+=double(s.population)/184756*s.scores.mean;
            down+=double(s.population)/184756*s.scores.negative/s.n;}
        check(pop==184756&&n==c.audit_worlds&&std::abs(mean-c.weighted_audit_mean)<1e-8&&std::abs(down-c.weighted_audit_downside)<1e-8,"audit weighting");
        check(c.accepted==(c.bernstein>0&&mean>0),"acceptance gate");
    }
    if(r.confirmation.level_veto)check(!r.confirmed&&r.chosen==r.fallback,"veto changed candidate");
    if(r.hierarchy_candidates){
        check(r.hierarchy_alpha>0&&r.attempts.size()<=r.hierarchy_candidates&&!r.attempts.empty(),"hierarchy accounting");
        check(r.hierarchy_alpha*r.hierarchy_candidates<=.05+1e-12,"baseline family error budget");
        check(r.hierarchy_level_alpha*r.hierarchy_level_tests<=.05+1e-12,"level family error budget");
        bool accepted=false;
        for(unsigned i=0;i<r.attempts.size();++i){
            auto a=r.attempts[i];check(!accepted,"continued after acceptance");
            if(i)check(a.comparison_mean3<=r.attempts[i-1].comparison_mean3+1e-8,"ranking changed after freeze");
            if(a.accepted)check(a.audited&&!a.level_veto&&a.final_lcb3>0&&a.audit_mean3>0&&a.order==r.chosen,"invalid hierarchical acceptance");
            accepted|=a.accepted;
        }
        check(r.confirmed==accepted,"hierarchy decision mismatch");
        if(!accepted)check(r.chosen==r.fallback,"unconfirmed candidate chosen");
    }
    if(r.comparison_worlds){
        check(r.comparison_keys>0&&r.comparison_requests<=r.dd_requests,"comparison accounting");
        for(auto e:r.comparison)check(std::accumulate(e.histogram.begin(),e.histogram.end(),0u)==r.comparison_worlds,"comparison histogram count");
    }
    if(r.proven_optimum)check(!r.dd_requests&&!r.discovery_worlds&&!r.comparison_worlds&&!r.confirmation_worlds,"unneeded sampling");
    for(auto e:r.discovery)check(std::accumulate(e.histogram.begin(),e.histogram.end(),0u)==r.discovery_worlds,"histogram count");
}
void report(const char* label,int id,const ContractOrderView& v,const OrderSearch& r,unsigned holdout,std::uint64_t seed){
    auto test=evaluate_orders(v,{r.baseline,r.chosen,r.challenger},holdout,seed);
    auto pair=paired_scores(v,r.chosen,r.baseline,holdout,seed);
    auto proposed=paired_scores(v,r.challenger,r.baseline,holdout,seed);
    const auto& c=r.confirmation;
    std::cout<<"CASE "<<label<<" id="<<id<<" twelve="<<v.twelve<<" leader="<<v.auction.first<<" owner="<<v.auction.owner<<" convention="<<int(v.convention)
      <<" old="<<r.baseline.bid<<" chosen="<<r.chosen.bid<<" challenger="<<r.challenger.bid<<" discard_old="<<r.baseline.discard<<" discard_chosen="<<r.chosen.discard
      <<" guaranteed="<<r.chosen_lower<<" proof="<<r.proven_optimum<<" confirmed="<<r.confirmed
      <<" legal="<<r.legal_orders<<" canonical="<<r.equivalence_orders<<" dominated="<<r.dominated_orders<<" dd="<<r.dd_requests
      <<" discovery="<<r.discovery_worlds<<" confirmation="<<r.confirmation_worlds<<" delta3="<<r.confirmation_delta3<<" lcb3="<<r.confirmation_lcb3
      <<" old_lcb3="<<c.old_hoeffding<<" tight_lcb3="<<c.tight_hoeffding<<" range_lo="<<c.theoretical_lo<<" range_hi="<<c.theoretical_hi
      <<" audit_strata="<<c.strata.size()<<" audit_worlds="<<c.audit_worlds<<" audit_mean3="<<c.weighted_audit_mean<<" audit_down="<<c.weighted_audit_downside
      <<" holdout_down="<<pair.negative<<" holdout_min3="<<pair.minimum<<" challenger_down="<<proposed.negative<<" challenger_min3="<<proposed.minimum
      <<" holdout="<<holdout<<" holdout_old="<<test[0].score3<<" holdout_chosen="<<test[1].score3<<" holdout_challenger="<<test[2].score3
      <<" old_hist=";for(auto n:test[0].histogram)std::cout<<n<<",";std::cout<<" chosen_hist=";for(auto n:test[1].histogram)std::cout<<n<<",";std::cout<<std::endl;
    if(r.hierarchy_candidates){
        std::cout<<"HIERARCHY "<<label<<" id="<<id<<" candidates="<<r.hierarchy_candidates<<" attempted="<<r.attempts.size()<<" alpha="<<r.hierarchy_alpha<<" level_tests="<<r.hierarchy_level_tests<<" level_alpha="<<r.hierarchy_level_alpha<<" comparison_dd="<<r.comparison_requests<<std::endl;
        for(auto a:r.attempts)std::cout<<"ATTEMPT "<<label<<" id="<<id<<" bid="<<a.order.bid<<" discard="<<a.order.discard<<" cmp_mean3="<<a.comparison_mean3<<" cmp_lcb3="<<a.comparison_lcb3<<" final_mean3="<<a.final_mean3<<" final_lcb3="<<a.final_lcb3<<" veto="<<a.level_veto<<" audited="<<a.audited<<" audit_mean3="<<a.audit_mean3<<" accepted="<<a.accepted<<std::endl;
    }
    if(r.confirmation_worlds)for(auto s:c.strata)std::cout<<"STRATUM "<<label<<" id="<<id<<" s="<<c.first_suit<<" t="<<c.second_suit<<" k="<<s.first_count<<" j="<<s.second_count<<" population="<<s.population<<" n="<<s.n<<" delta3="<<s.scores.mean<<" down="<<s.scores.negative<<" min3="<<s.scores.minimum<<std::endl;
}
// Exact binomial coverage check, not simulated draws. X=1 with p, else 0.
// Enumerate every sample count and sum exact probabilities of LCB > truth.
void test_bernstein(){
    check(empirical_bernstein_lower(1,0,1,1,2,.05)==1,"deterministic Bernstein");
    check(empirical_bernstein_lower(1,0,0,1,2,.05)<1,"zero variance treated as certainty");
    check(empirical_bernstein_lower(1,0,0,1,512,.05)<1,"unseen tail penalty absent");
    double worst=0;unsigned cases=0;
    for(unsigned n:{2u,8u,32u,128u,256u,512u,1024u})
        for(double p:{.0001,.001,.003095975232,.01,.025,.05,.1,.25,.5,.75,.9,.95,.975,.99,.999,.9999}){
            double err=0;
            for(unsigned k=0;k<=n;++k){
                double m=double(k)/n,var=m*(1-m)*n/(n-1);
                double l=empirical_bernstein_lower(m,var,0,1,n,.05);
                if(l>p+1e-12)err+=std::exp(std::lgamma(n+1.)-std::lgamma(k+1.)-std::lgamma(n-k+1.)+k*std::log(p)+(n-k)*std::log1p(-p));
            }
            worst=std::max(worst,err);++cases;check(err<=.05+1e-10,"Bernstein coverage violated");
        }
    std::cout<<"BERNSTEIN_COVERAGE cases="<<cases<<" max_noncoverage="<<worst<<std::endl;
}
int main(){
    std::cout<<std::setprecision(10);
    test_bernstein();
    static_assert(!std::is_constructible_v<ContractOrderView,TableDeal>);
    auto start=std::chrono::steady_clock::now();
    for(auto c:{Convention::Sochi,Convention::Rostov,Convention::Leningrad})
        for(int b=0;b<=last_bid;++b)if(b!=misere_bid){
            for(int t=0;t<10;++t)check(single_whist_score3(b,t,c)<=single_whist_score3(b,t+1,c),"nonmonotone financial score");
        }
    check(paired_lower_bound(1,1,1,2,.05)==1,"deterministic bound");
    check(paired_lower_bound(0,-100,100,2,.05)<0,"uncertainty ignored");
    check(paired_lower_bound(90,-100,100,10000,.05)>0,"confirmation never accepts");
    Mask strong=cards({"CA","CK","CQ","CJ","CT","C9","C8","C7","SA","SK","SQ","SJ"});
    auto all=allocations(strong);check(all.size()==184756,"support size");
    std::array<unsigned,5> splits{};std::array<Mask,5> witness{};
    for(auto w:all){int n=std::popcount(w&255u);++splits[n];witness[n]=w;}
    std::cout<<"TRUMP_SPLITS ";for(auto n:splits)std::cout<<n<<",";std::cout<<std::endl;
    ContractOrderView v{strong,auction(0,0),Convention::Sochi};
    ContractOrder bad{rank(10,0),cards({"SA","SK"})},good{rank(10,0),cards({"C8","C7"})};
    check(cash_certificate(v,bad).lower()==2&&cash_certificate(v,good).lower()==10,"unsafe discard certificate");
    check(canonical_discard(strong,bad.discard)==cards({"SQ","SJ"}),"honor run canonicalization");
    std::uint64_t nodes=0;
    for(int i=0;i<5;++i){
        check(optimized_uncached(position(v,good,witness[i]))==10,"safe ten counterexample");
        int x=optimized_uncached(position(v,bad,witness[i]));
        check((i==2)==(x==10),"bad discard trump split");
        // Verify certificate against every legal reply in one layout of
        // each trump split; bounded memoized state traversal.
        Seen seen;verify_path(position(v,good,witness[i]),cash_certificate(v,good).leads,0,seen,nodes);
    }
    std::cout<<"ADVERSARIAL_CERTIFICATE_NODES "<<nodes<<std::endl;
    // The former failure must be impossible, even with one sample and any
    // seed. Every convention and every own-lead seat rotation.
    for(int seat=0;seat<3;++seat)for(int co=0;co<3;++co)for(unsigned seed=0;seed<32;++seed){
        ContractOrderView z{strong,auction(seat,seat),static_cast<Convention>(co)};
        auto r=search_order(z,{1,1,.05},seed);verify_search(z,r);
        check(r.proven_optimum&&level(r.chosen.bid)==10&&r.chosen_lower==10,"failed guaranteed upgrade");
        check(r.chosen.discard!=bad.discard,"discarded controlling trumps");
        if(seed==0)report("GUARANTEED",seat*3+co,z,r,16,202612040501ULL);
    }
    // Independent rank-equivalence and certificate differential checks:
    // actual uncanonicalized positions, multiple random allocations,
    // both own/enemy lead, every suit and no-trump.
    std::mt19937_64 rng(202612040502ULL);
    unsigned comparisons=0,nontrivial=0,certified=0;
    for(int id=0;id<24;++id){
        auto d=table_deal(rng(),id%3);int owner=(id/3)%3;
        ContractOrderView z{d.hands[owner]|d.talon,auction(d.leader,owner),Convention::Sochi};
        auto w=d.hands[(owner+1)%3];
        for(Mask a=z.twelve;a;a&=a-1)for(Mask c=a&(a-1);c;c&=c-1){
            auto dead=bit(std::countr_zero(a))|bit(std::countr_zero(c));
            auto canon=canonical_discard(z.twelve,dead);
            check(canonical_discard(z.twelve,canon)==canon,"canonical not idempotent");
            for(int m=0;m<5;++m){
                ContractOrder o{rank(6,m),dead},q{rank(6,m),canon};
                auto cert=cash_certificate(z,o);
                int t=optimized(position(z,o,w));
                check(t>=cert.lower(),"unsound certificate");
                check(cert.lower()==cash_certificate(z,q).lower(),"noninvariant certificate");
                if(canon!=dead){check(t==optimized(position(z,q,w)),"equivalence changes DD");++nontrivial;}
                if(cert.lower()>0)++certified;
                ++comparisons;
            }
        }
        // Verify actor-local same inputs after swapping true opponents.
        auto view=[&](const TableDeal& deal){return ContractOrderView{deal.hands[owner]|deal.talon,z.auction,z.convention};};
        ContractOrder o{rank(6,0),discard_bot(z.twelve,rank(6,0),1)};
        auto x=evaluate_orders(view(d),{o},4,42);
        std::swap(d.hands[(owner+1)%3],d.hands[(owner+2)%3]);
        check(x==evaluate_orders(view(d),{o},4,42),"concealed swap changed result");
    }
    std::cout<<"DIFFERENTIAL comparisons="<<comparisons<<" nontrivial_equivalence="<<nontrivial<<" positive_bounds="<<certified<<std::endl;
    // Audit the former failure directly, independently of discovery. A
    // safe ten-trick contract dominates a speculative ten-trick contract
    // even when an IID sample happens to be favorable.
    auto risk=confirm_orders(v,bad,good,{2,2,.05,4,128},202612040601ULL,202612040602ULL);
    check(!risk.accepted&&risk.weighted_audit_mean<0,"speculative discard displaced guaranteed contract");
    check(risk.theoretical_hi==0,"speculative candidate can exceed global optimum");
    std::cout<<"ADVERSE_FIXTURE mean3="<<risk.weighted_audit_mean<<" downside="<<risk.weighted_audit_downside<<" strata="<<risk.strata.size()<<" audit_worlds="<<risk.audit_worlds<<std::endl;
    // Actual historical hand after talon, hypothetical legal six-spade
    // floor. Independent third seed reserved for out-of-sample assessment.
    Mask kaplun=cards({"SA","SK","SJ","S8","S7","CA","CK","C8","C7","DA","H8","H7"});
    // Fixed AK-B-004 pair: audit every spade/club length combination.
    // The exact mass of Kaplun's excluded layouts must not disappear.
    ContractOrderView kv{kaplun,auction(0,0),Convention::Sochi};
    Mask hearts=cards({"H8","H7"});
    auto kr=confirm_orders(kv,{rank(8,0),hearts},{rank(6,0),hearts},{32,512,.05,4,128},202612040603ULL,202612040604ULL);
    check(kr.first_suit==0&&kr.second_suit==3&&kr.strata.size()==20,"wrong AK-B-004 audit partition");
    unsigned extreme=0,extreme_samples=0;
    for(auto s:kr.strata)if((s.first_count==0&&s.second_count==0)||(s.first_count==3&&s.second_count==4)){
        extreme+=s.population;extreme_samples+=s.n;
        check(s.scores.negative==s.n,"extreme payoff not penalized");
    }
    check(extreme==572&&extreme_samples>=8,"missing Kaplun extremes");
    std::cout<<"KAPLUN_EXTREMES population="<<extreme<<" n="<<extreme_samples<<" total_strata="<<kr.strata.size()<<" mean3="<<kr.uniform.mean<<" old_lcb3="<<kr.old_hoeffding<<" tight_lcb3="<<kr.tight_hoeffding<<" bernstein3="<<kr.bernstein<<" audit_mean3="<<kr.weighted_audit_mean<<" accepted="<<kr.accepted<<std::endl;
    unsigned strategic_failures=0;
    for(int leader=0;leader<3;++leader)for(int co=0;co<3;++co){
        ContractOrderView z{kaplun,auction(leader,0),static_cast<Convention>(co)};
        auto r=search_order(z,{32,512,.05},202612040503ULL+leader);
        verify_search(z,r);report("AK-B-004",leader*3+co,z,r,512,202612040504ULL+leader);
        auto prev=search_order_revision3(z,{32,512,.05},202612040503ULL+leader);
        // Same historical evaluation as before, plus a separate common
        // holdout to detect financial regression vs revision 3. No forced
        // denomination or contract level in the selector.
        auto pair=paired_scores(z,r.chosen,prev.chosen,2048,202612041101ULL+leader);
        std::cout<<"AK004_VS_REV3 id="<<leader*3+co<<" rev3="<<prev.chosen.bid<<" rev5="<<r.chosen.bid<<" gain3="<<pair.mean<<" down="<<pair.negative<<" min3="<<pair.minimum<<std::endl;
        if(r.chosen==r.fallback){++strategic_failures;std::cout<<"STRATEGIC_FAILURE AK-B-004 id="<<leader*3+co<<" reason=fallback"<<std::endl;}
        // Preserve the accepted historical order in all nine configs or
        // independently demonstrate financial noninferiority. A different
        // order with a negative empirical paired mean is a regression gate.
        if(pair.mean< -1e-9){++strategic_failures;std::cout<<"STRATEGIC_FAILURE AK-B-004 id="<<leader*3+co<<" reason=paired_financial_regression"<<std::endl;}
    }
    // Preregistered fresh diverse deals (not filtered by favorable result).
    // For ordinary 6S/7S/8S floors these are diagnostic conditional orders,
    // not a calibrated auction population. All seeds reported, no exclusions.
    for(int id=0;id<36;++id){
        auto d=table_deal(rng(),id%3);int owner=(id/3)%3;
        ContractOrderView z{d.hands[owner]|d.talon,auction(d.leader,owner,5*((id/9)%3)),static_cast<Convention>(id%3)};
        auto r=search_order(z,{24,256,.05},rng());verify_search(z,r);
        report("FRESH",id,z,r,256,rng());
    }
    Auction high(0);high.finished=true;high.owner=0;high.high=rank(10,4);
    ContractOrderView only{strong,high,Convention::Sochi};
    auto q=search_order(only,{1,1,.05},17);verify_search(only,q);
    check(q.chosen.bid==high.high&&q.proven_optimum,"only legal contract");
    bool rejected=false;try{evaluate_orders(only,{{rank(6,0),q.chosen.discard}},1,1);}catch(const std::invalid_argument&){rejected=true;}
    check(rejected,"accepted below auction floor");
    // Original #55 exact pre-registered deal/analysis stream. Revision 3
    // must reproduce the bad order; revision 5 must not retain it.
    std::mt19937_64 dr(202612040701ULL),ar(202612040711ULL);
    std::uint64_t ds=0,as=0;for(int i=0;i<=55;++i){ds=dr();as=ar();}
    auto d55=table_deal(ds,55%3);Auction a55(d55.leader);
    while(!a55.finished)a55.say(bid_bot(a55,d55.hands[a55.turn]));
    for(int co=0;co<3;++co){
        ContractOrderView z{d55.hands[a55.owner]|d55.talon,a55,static_cast<Convention>(co)};
        auto old=search_order_revision3(z,{32,512,.05,4,128,512},as);
        auto now=search_order(z,{32,512,.05,4,128,512},as);verify_search(z,now);
        check(old.chosen.bid==rank(10,2)&&old.chosen.discard==(bit(2)|bit(26)),"rev3 #55 not reproduced");
        if(now.chosen==old.chosen){++strategic_failures;std::cout<<"STRATEGIC_FAILURE FIX55 co="<<co<<" reason=retained_bad_order"<<std::endl;}
        auto pair=paired_scores(z,now.chosen,old.chosen,2048,202612041001ULL);
        report("FIX55",co,z,now,512,202612041102ULL);
        std::cout<<"FIX55 co="<<co<<" discovery="<<now.discovery_winner.bid<<" selected="<<now.challenger.bid<<" chosen="<<now.chosen.bid<<" discard="<<now.chosen.discard
          <<" veto="<<now.confirmation.level_veto<<" cmp_keys="<<now.comparison_keys<<" cmp_dd="<<now.comparison_requests<<" gain3="<<pair.mean<<" down="<<pair.negative<<" min3="<<pair.minimum<<std::endl;
        if(pair.mean<=0){++strategic_failures;std::cout<<"STRATEGIC_FAILURE FIX55 co="<<co<<" reason=no_paired_gain"<<std::endl;}
        // Verify final-sample veto directly on old risky choice, without
        // selecting a new candidate from this sample.
        auto veto=confirm_orders(z,old.chosen,old.baseline,{32,2048,.05,4,128,512},202612040902ULL,202612040903ULL,true);
        if(!veto.level_veto){++strategic_failures;std::cout<<"STRATEGIC_FAILURE FIX55 co="<<co<<" reason=missing_veto"<<std::endl;}
    }
    std::cout<<"STRATEGIC_FAILURE_COUNT "<<strategic_failures<<std::endl;
    if(strategic_failures){std::cout<<"CONTRACT ORDER HIERARCHY REJECTED"<<std::endl;return 1;}
    std::cout<<"CONTRACT ORDER HIERARCHY VERIFIED elapsed_ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()<<std::endl;
}
