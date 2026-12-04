#include "contract_closed_harness.hpp"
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
