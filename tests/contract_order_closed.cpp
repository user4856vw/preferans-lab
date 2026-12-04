#include "contract_order.hpp"
#include "training.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <type_traits>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
// Public state updates use only played cards, public talon, contract and
// opening seat. No access to TableDeal or Position.
struct PublicPlay {
    int leader,dec,trump;
    Mask available=~Mask{0};
    std::array<int,3> remaining{10,10,10},tricks{};
    std::array<Mask,3> forbidden{};
    std::vector<int> table;
    PublicPlay(int first,int declarer,int mode,Mask talon):leader(first),dec(declarer),trump(mode){
        for(int i=0;i<3;++i)if(i!=dec)forbidden[i]=talon;
    }
    int next() const{return (leader+int(table.size()))%3;}
    InformationSet view(Mask own,Mask own_discard)const{
        int actor=next();
        check((actor==dec?std::popcount(own_discard)==2:own_discard==0),"private discard crossed boundary");
        InformationSet x;x.observer=actor;x.leader=leader;x.declarer=dec;x.trump=trump;
        x.own=own;x.unseen=available&~own&~own_discard;x.remaining=remaining;x.forbidden=forbidden;x.table=table;
        check(std::popcount(own)==remaining[actor]&&!(own&~available),"invalid actor cards");
        return x;
    }
    void observe(int card){
        int who=next();check(card>=0&&card<32&&(available&bit(card))&&remaining[who]>0,"invalid public card");
        int s=card/8;
        if(!table.empty()&&s!=table[0]/8){
            forbidden[who]|=Mask(255)<<(8*(table[0]/8));
            if(trump!=no_trump&&s!=trump)forbidden[who]|=Mask(255)<<(8*trump);
        }
        available&=~bit(card);--remaining[who];table.push_back(card);
        if(table.size()==3){
            int w=0;
            for(int i=1;i<3;++i){
                int a=table[i],b=table[w];
                if(a/8==b/8?a<b:(a/8==trump&&b/8!=trump))w=i;
            }
            leader=(leader+w)%3;++tricks[leader];table.clear();
        }
    }
};
static_assert(!std::is_constructible_v<PublicPlay,Position>);
bool same(const InformationSet& a,const InformationSet& b){
    return a.observer==b.observer&&a.leader==b.leader&&a.declarer==b.declarer&&a.trump==b.trump&&a.misere==b.misere&&
        a.own==b.own&&a.unseen==b.unseen&&a.remaining==b.remaining&&a.forbidden==b.forbidden&&a.table==b.table;
}
// No actual Position, full deal, actual dead cards for defenders, or deal
// seed is accepted by the policy. Hypothetical worlds only.
int decision(const InformationSet& x,int taken,unsigned samples,std::uint64_t seed,DecisionPolicy policy){
    Mask m=x.own;
    if(!x.table.empty()){
        Mask f=m&(Mask(255)<<(8*(x.table[0]/8)));
        if(f)m=f;else if(x.trump!=no_trump){
            f=m&(Mask(255)<<(8*x.trump));if(f)m=f;
        }
    }
    check(m!=0,"empty legal set");
    if(std::has_single_bit(m))return std::countr_zero(m);
    auto e=world_estimates(x,samples,seed,taken,true);
    int card=select_move(x,e.estimates,policy,taken);check(m&bit(card),"policy returned illegal move");return card;
}
struct Counters{std::uint64_t views=0,swap=0,distinct=0,decisions=0;};
struct Result{std::array<int,3> tricks{};std::vector<int> path;unsigned whist=0;int dd=0,conditional=0,automatic=0;};
int score3(const c::Ledger& l,int d,c::Convention co){
    int a=(d+1)%3,b=(d+2)%3;
    int pool=2*l.pool[d]-l.pool[a]-l.pool[b];
    int mountain=l.mountain[a]+l.mountain[b]-2*l.mountain[d];
    int net=l.whists[d][a]+l.whists[d][b]-l.whists[a][d]-l.whists[b][d];
    return 10*((c::leningrad(co)?2:1)*pool+mountain)+3*net;
}
Result game(const TableDeal& deal,const c::Auction& a,c::ContractOrder order,c::Convention co,
    unsigned samples,DecisionPolicy policy,std::uint64_t seed,Counters& counts,bool audit){
    check(a.contract_allowed(order.bid),"illegal final order");
    auto initial=c::contract(deal,a.owner,order.bid,order.discard),p=initial;
    PublicPlay pub(a.first,a.owner,c::mode(order.bid),deal.talon);
    Result r;r.dd=optimized(initial);
    for(int i=0;i<3;++i)if(i!=a.owner&&c::whist_bot(initial.hand[i],order.bid))r.whist|=1u<<i;
    std::mt19937_64 rng(seed);
    for(unsigned ply=0;ply<30;++ply){
        int actor=p.next();check(actor==pub.next(),"public turn mismatch");
        // Trusted table boundary: exactly own current cards, plus own
        // discard only for declarer. No other private information.
        Mask private_dead=actor==a.owner?order.discard:0;
        auto x=pub.view(p.hand[actor],private_dead);
        auto reference=table_replay(initial,deal.talon,r.path);
        check(same(x,table_information(reference,order.discard,false)),"production projection differs");
        ++counts.views;
        std::uint64_t key=rng();
        int card=decision(x,pub.tricks[a.owner],samples,key,policy);++counts.decisions;
        // On fixed early/middle plies, construct another feasible concealed
        // allocation using only the actor-local view. Re-project the public
        // state through the existing production adapter. Hidden replacement
        // may also change defender-unknown discard.
        if(audit&&(ply==0||ply==1||ply==2||ply==9||ply==17)){
            PreparedSampler sampler(x);std::mt19937_64 ar(key^0x9e3779b97f4a7c15ULL);
            auto alt=sampler.draw(ar);
            if(alt.hand!=p.hand)++counts.distinct;
            Mask used=alt.hand[0]|alt.hand[1]|alt.hand[2];
            Mask dead=pub.available&~used;
            auto projected=reference;projected.p=alt;
            auto y=table_information(projected,dead,false);
            check(same(x,y),"hidden substitution changed actor view");
            check(decision(y,pub.tricks[a.owner],samples,key,policy)==card,"hidden substitution changed policy");
            ++counts.swap;
        }
        check(legal(p)&bit(card),"actor policy illegal at table");
        p=play(p,card).first;pub.observe(card);r.path.push_back(card);
        check(p.leader==pub.leader&&p.table==pub.table,"public trick winner mismatch");
    }
    r.tricks=pub.tricks;check(r.tricks[0]+r.tricks[1]+r.tricks[2]==10,"trick conservation");
    unsigned single=1u<<((a.owner+1)%3);
    r.conditional=score3(c::settlement(a.owner,order.bid,single,r.tricks,true,co),a.owner,co);
    check(r.conditional==c::single_whist_score3(order.bid,r.tricks[a.owner],co),"conditional settlement mismatch");
    // All-pass defence: game is not played in production, counterfactual
    // closed-play path above still available for the controlled endpoint.
    r.automatic=score3(c::settlement(a.owner,order.bid,r.whist,r.tricks,r.whist!=0,co),a.owner,co);
    return r;
}
void result(const char* label,const Result& r,int dec){
    std::cout<<",\""<<label<<"\":{\"dd\":"<<r.dd<<",\"tricks\":"<<r.tricks[dec]<<",\"conditional3\":"<<r.conditional
      <<",\"automatic3\":"<<r.automatic<<",\"whist\":"<<r.whist<<",\"path\":[";
    for(unsigned i=0;i<r.path.size();++i){if(i)std::cout<<",";std::cout<<r.path[i];}
    std::cout<<"],\"all_tricks\":["<<r.tricks[0]<<","<<r.tricks[1]<<","<<r.tricks[2]<<"]}";
}
int main(int argc,char** argv){
    check(argc==3,"convention/shard arguments");
    int co=std::stoi(argv[1]),shard=std::stoi(argv[2]);check(co>=0&&co<=2&&shard>=0&&shard<=1,"invalid shard");
    auto conv=static_cast<c::Convention>(co);
    const c::OrderConfig cfg{32,512,.05,4,128};
    std::cout<<std::setprecision(12);
    Counters counts;
    for(int fresh=0;fresh<=1;++fresh){
        // Recreate exactly the 80 offered primary P0.4b deals and selection
        // seeds; independent replication 40 new deals. Shards do not overlap.
        unsigned offered=0,ordinary=0,allpass=0,misere=0;
        std::mt19937_64 dr(fresh?202612040801ULL:202612040701ULL),
            ar(fresh?202612040811ULL:202612040711ULL),pr(202612040821ULL+fresh);
        for(unsigned id=0;id<(fresh?40u:80u);++id){
            auto ds=dr(),as=ar(),ps=pr();
            if(id%2!=unsigned(shard))continue;
            ++offered;auto d=table_deal(ds,id%3);c::Auction a(d.leader);
            std::vector<int> calls;
            while(!a.finished){int b=c::bid_bot(a,d.hands[a.turn]);check(a.allowed(b),"invalid bid");a.say(b);calls.push_back(b);check(calls.size()<=60,"auction termination");}
            std::cout<<"OFFER {\"co\":"<<co<<",\"fresh\":"<<fresh<<",\"id\":"<<id<<",\"owner\":"<<a.owner<<",\"high\":"<<a.high<<",\"seed\":\""<<ds<<"\"}"<<std::endl;
            if(a.owner<0){++allpass;continue;}if(a.high==c::misere_bid){++misere;continue;}++ordinary;
            const c::ContractOrderView v{d.hands[a.owner]|d.talon,a,conv};
            auto search=c::search_order(v,cfg,as);
            check(a.contract_allowed(search.chosen.bid),"illegal chosen contract");
            bool equivalent=search.chosen.bid==search.baseline.bid&&
                c::canonical_discard(v.twelve,search.chosen.discard)==c::canonical_discard(v.twelve,search.baseline.discard);
            // Do not skip equivalent discards: tactical equivalence under DD
            // does NOT imply equal behavior under imperfect-information play.
            for(int policy=0;policy<2;++policy){
                auto pol=policy?DecisionPolicy::Mean:DecisionPolicy::Vote;unsigned samples=policy?32:16;
                auto start=std::chrono::steady_clock::now();
                auto old=game(d,a,search.baseline,conv,samples,pol,ps,counts,true);
                auto newer=search.chosen==search.baseline?old:game(d,a,search.chosen,conv,samples,pol,ps,counts,true);
                auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
                std::cout<<"CASE {\"co\":"<<co<<",\"fresh\":"<<fresh<<",\"id\":"<<id<<",\"policy\":"<<policy<<",\"samples\":"<<samples
                  <<",\"owner\":"<<a.owner<<",\"leader\":"<<d.leader<<",\"twelve\":"<<v.twelve
                  <<",\"old_bid\":"<<search.baseline.bid<<",\"new_bid\":"<<search.chosen.bid<<",\"old_discard\":"<<search.baseline.discard
                  <<",\"new_discard\":"<<search.chosen.discard<<",\"equivalent\":"<<equivalent<<",\"identical\":"<<(search.chosen==search.baseline)
                  <<",\"confirmed\":"<<search.confirmed<<",\"ms\":"<<ms;
                result("old",old,a.owner);result("new",newer,a.owner);std::cout<<"}"<<std::endl;
            }
        }
        check(offered==ordinary+allpass+misere,"coverage");
        std::cout<<"COHORT {\"co\":"<<co<<",\"shard\":"<<shard<<",\"fresh\":"<<fresh<<",\"offered\":"<<offered<<",\"ordinary\":"<<ordinary<<",\"allpass\":"<<allpass<<",\"misere\":"<<misere<<"}"<<std::endl;
    }
    std::cout<<"AUDIT {\"co\":"<<co<<",\"shard\":"<<shard<<",\"views\":"<<counts.views<<",\"swaps\":"<<counts.swap<<",\"distinct\":"<<counts.distinct<<",\"decisions\":"<<counts.decisions<<"}"<<std::endl;
    std::cout<<"P0.4c CLOSED PLAY COMPLETED"<<std::endl;
}
