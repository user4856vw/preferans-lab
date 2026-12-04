#include "contract_order.hpp"
#include <iostream>
#include <numeric>
#include <chrono>
#include <type_traits>
#include <set>
#include <cmath>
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
    if(r.confirmed)check(r.confirmation_lcb3>0&&r.chosen==r.challenger,"confirmation contract");
    if(r.proven_optimum)check(!r.dd_requests&&!r.discovery_worlds&&!r.confirmation_worlds,"unneeded sampling");
    for(auto e:r.discovery)check(std::accumulate(e.histogram.begin(),e.histogram.end(),0u)==r.discovery_worlds,"histogram count");
}
void report(const char* label,int id,const ContractOrderView& v,const OrderSearch& r,unsigned holdout,std::uint64_t seed){
    auto test=evaluate_orders(v,{r.baseline,r.chosen,r.challenger},holdout,seed);
    std::cout<<"CASE "<<label<<" id="<<id<<" twelve="<<v.twelve<<" leader="<<v.auction.first<<" owner="<<v.auction.owner<<" convention="<<int(v.convention)
      <<" old="<<r.baseline.bid<<" chosen="<<r.chosen.bid<<" challenger="<<r.challenger.bid<<" discard_old="<<r.baseline.discard<<" discard_chosen="<<r.chosen.discard
      <<" guaranteed="<<r.chosen_lower<<" proof="<<r.proven_optimum<<" confirmed="<<r.confirmed
      <<" legal="<<r.legal_orders<<" canonical="<<r.equivalence_orders<<" dominated="<<r.dominated_orders<<" dd="<<r.dd_requests
      <<" discovery="<<r.discovery_worlds<<" confirmation="<<r.confirmation_worlds<<" delta3="<<r.confirmation_delta3<<" lcb3="<<r.confirmation_lcb3
      <<" holdout="<<holdout<<" holdout_old="<<test[0].score3<<" holdout_chosen="<<test[1].score3<<" holdout_challenger="<<test[2].score3
      <<" old_hist=";for(auto n:test[0].histogram)std::cout<<n<<",";std::cout<<" chosen_hist=";for(auto n:test[1].histogram)std::cout<<n<<",";std::cout<<std::endl;
}
int main(){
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
    // Actual historical hand after talon, hypothetical legal six-spade
    // floor. Independent third seed reserved for out-of-sample assessment.
    Mask kaplun=cards({"SA","SK","SJ","S8","S7","CA","CK","C8","C7","DA","H8","H7"});
    for(int leader=0;leader<3;++leader)for(int co=0;co<3;++co){
        ContractOrderView z{kaplun,auction(leader,0),static_cast<Convention>(co)};
        auto r=search_order(z,{32,512,.05},202612040503ULL+leader);
        verify_search(z,r);report("AK-B-004",leader*3+co,z,r,512,202612040504ULL+leader);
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
    std::cout<<"CONTRACT ORDER HIERARCHY VERIFIED elapsed_ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()<<std::endl;
}
