// Diagnostic census, NOT a release acceptance test or an information-set policy.
#include "competitive.hpp"
#include "pickup_advice.hpp"
#include "training.hpp"
#include <iostream>
#include <numeric>
#include <sstream>
#include <tuple>
#include <chrono>
using namespace pref;
namespace c=competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
Mask mask(std::string s){
    std::istringstream in(s);std::string t;Mask h=0;
    while(in>>t){int su=std::string("SHDC").find(t.at(0)),ra=std::string("AKQJT987").find(t.at(1));check(su>=0&&su<4&&ra>=0&&ra<8,"fixture card");check(!(h&bit(su*8+ra)),"duplicate fixture card");h|=bit(su*8+ra);}
    return h;
}
int card(std::string s){return std::countr_zero(mask(s));}
struct Choice{int bid=-1;Mask discard=0;int successes=-1,total=-1;};
Choice legacy_sampled_choice(Mask twelve,Mask allowed,int relative_leader,uint64_t seed){
    pickup::Search search({twelve,0,allowed,relative_leader,seed});auto result=search.advance(8);Choice best;
    for(const auto& row:result.rows)for(int b=0;b<=25;++b)if((allowed&bit(b))&&row.mode==c::mode(b)){
        int success=0,total=0;
        for(int k=0;k<=10;++k){total+=k*row.histogram[k];if(b==15?k==0:k>=c::level(b))success+=row.histogram[k];}
        // Frozen independent reference for the historical v1 selector.
        int merit=b==15?-total:total;
        auto key=std::tuple{success,-c::level(b),merit,-b,~row.discard};
        auto old=std::tuple{best.successes,best.bid<0?0:-c::level(best.bid),best.total,-best.bid,~best.discard};
        if(best.bid<0||key>old)best={b,row.discard,success,merit};
    }
    check(best.bid>=0,"no sampled choice");return best;
}
Mask allowed(const c::Auction& a){Mask out=0;for(int b=0;b<=25;++b)if(a.contract_allowed(b))out|=bit(b);return out;}
int dd(const TableDeal& d,int p,int b,Mask discard){return optimized(c::contract(d,p,b,discard));}
void fixture(const char* id,std::array<Mask,3> hands,Mask talon,Mask discard,std::vector<int> bids,std::string play){
    int dec=2;TableDeal d;d.leader=0;d.talon=talon;d.hands=hands;d.hands[dec]=(hands[dec]|discard)&~talon;
    check(std::popcount(d.hands[dec])==10&&!(d.hands[0]&d.hands[1])&&!(d.hands[dec]&(d.hands[0]|d.hands[1]|talon)),"pre-deal partition");
    auto a=c::replay_auction(0,bids);check(a.finished&&a.owner==dec,"fixture auction");
    auto p=c::contract(d,dec,a.high,discard);check(p.hand==hands,"post-discard reconstruction");
    int initial=optimized(p),actual=0,regret=0,steps=0,maxloss=0;
    std::istringstream input(play);std::string s;
    while(input>>s){
        int k=card(s),before=optimized(p),actor=p.next();auto [next,g]=pref::play(p,k);
        int delta=(actor==dec?1:-1)*(before-g-optimized(next));
        check(delta>=0,"DD oracle inconsistency");
        regret+=delta>0;maxloss=std::max(maxloss,delta);actual+=g;p=next;++steps;
    }
    check(steps==30&&!(p.hand[0]|p.hand[1]|p.hand[2]),"complete fixture");
    auto botdiscard=c::discard_bot(d.hands[dec]|d.talon,a.high,123);
    std::cout<<"FIXTURE,"<<id<<",floor,"<<a.high<<",dd,"<<initial<<",actual,"<<actual
      <<",dd_regret_moves,"<<regret<<",max_loss,"<<maxloss<<",legacy_discard_matches,"<<(botdiscard==discard)<<",fixed_discard_DD";
    for(int m=0;m<5;++m)std::cout<<','<<dd(d,dec,c::rank(6,m),discard);
    auto selected=legacy_sampled_choice(d.hands[dec]|talon,allowed(a),1,123);
    auto production=pickup::choose_contract({d.hands[dec]|talon,0,allowed(a),1,123,pickup::Policy::RiskFirstV1},pickup::v1_bot_worlds);
    check(production.bid==selected.bid&&production.discard==selected.discard,"historical selector differs from v1 audit reference");
    check(a.contract_allowed(production.bid)&&std::popcount(production.discard)==2&&!(production.discard&~(d.hands[dec]|talon)),"historical pickup legality");
    check(production.bid!=a.high&&dd(d,dec,production.bid,production.discard)>=c::level(production.bid),"LIVE-BID historical fixture still under contract");
    auto live=pickup::choose_contract({d.hands[dec]|talon,0,allowed(a),1,123,pickup::Policy::SuccessThenLevelV2},pickup::v2_bot_worlds);
    check(a.contract_allowed(live.bid),"v2 pickup legality");
    std::cout<<",v1_sampled_bid,"<<selected.bid<<",v1_sampled_discard,"<<selected.discard<<",v1_sampled_successes,"<<selected.successes<<",v1_actual_DD,"<<dd(d,dec,selected.bid,selected.discard)
        <<",v2_sampled_bid,"<<live.bid<<",v2_sampled_discard,"<<live.discard<<",v2_sampled_successes,"<<live.successes<<",v2_actual_DD,"<<dd(d,dec,live.bid,live.discard)<<'\n';
}
struct Census{int pass=0,misere=0,ordinary=0,preweak=0,postweak=0,shorttrump=0,better=0,shortbetter=0;};
struct Cohort{int n=0,under=0,alt_make=0,alt_gain=0,whist_n=0,whist_norm_impossible=0,pickup_n=0,pickup_under=0,pickup_improved=0,pickup_worse=0;};
void play_audit(const TableDeal& d,int dec,int bid,Mask dead,uint64_t seed,int budget){
    Position p=c::contract(d,dec,bid,dead);std::vector<int> hist;int regret=0,big=0,known=0,known_bad=0,forced=0,mean_diff=0;unsigned decisions=0;
    auto initial=p;int base=optimized(p);std::array<int,3> tricks{};
    while(hist.size()<30){
        auto replay=table_replay(initial,d.talon,hist);
        const auto& current=replay.p;int actor=current.next();
        auto legalmask=legal(current);int chosen=-1;bool exact_one=false;
        if(std::has_single_bit(legalmask)){chosen=std::countr_zero(legalmask);++forced;}
        else{
            auto x=table_information(replay,dead,misere_exposed(current.misere,d.leader,dec,hist.size()));
            std::mt19937_64 rng(seed);for(unsigned i=0;i<hist.size();++i)rng();
            auto estimate=world_estimates(x,budget,rng(),replay.tricks[dec],true);
            auto policy=current.misere&&actor==dec?DecisionPolicy::Zero:DecisionPolicy::VoteThenMean;
            chosen=select_move(x,estimate.estimates,policy,replay.tricks[dec]);
            exact_one=estimate.exact&&estimate.worlds==1;known+=exact_one;
            if(policy==DecisionPolicy::VoteThenMean)mean_diff+=chosen!=select_move(x,estimate.estimates,DecisionPolicy::Mean,replay.tricks[dec]);
            ++decisions;
        }
        check(chosen>=0&&(legalmask&bit(chosen)),"illegal production decision");
        int before=optimized(current);auto [next,g]=pref::play(current,chosen);
        int sign=((actor==dec)!=current.misere)?1:-1;
        int loss=sign*(before-g-optimized(next));check(loss>=0,"DD oracle inconsistency");
        regret+=loss>0;big+=loss>=2;known_bad+=exact_one&&loss>0;
        hist.push_back(chosen);
    }
    auto replay=table_replay(initial,d.talon,hist);
    std::cout<<"PLAY,"<<seed<<','<<bid<<','<<base<<','<<replay.tricks[dec]<<','<<decisions<<','<<forced<<','<<regret<<','<<big<<','<<known<<','<<known_bad<<','<<mean_diff<<'\n';
}
int main(int argc,char** argv){
    int count=argc>1?std::stoi(argv[1]):10000,dd_limit=argc>2?std::stoi(argv[2]):32,pick_limit=argc>3?std::stoi(argv[3]):8;
    check(count>0&&count<=100000&&dd_limit>=0&&dd_limit<=1000&&pick_limit>=0&&pick_limit<=dd_limit,"audit budget");
    fixture("LIVE-BID-001",{mask("ST S8 S7 HQ HT DT D9 D8 CK C7"),mask("SQ SJ S9 HA H9 DA DK D7 CQ CT"),mask("SA SK HK HJ H8 H7 CA CJ C9 C8")},
      mask("HK DJ"),mask("DQ DJ"),{-1,-1,0},"S8 SQ SK SA S7 S9 CA C7 CT CJ CK CQ HT HA H8 DA H7 DT DK HJ D9 SJ C8 ST D7 C9 D8 HQ H9 HK");
    fixture("LIVE-BID-002",{mask("SJ S8 H9 H7 DQ D9 D8 CA CJ C7"),mask("SA SQ ST S9 H8 DK DJ DT D7 C8"),mask("SK HA HK HQ HJ DA CK CQ CT C9")},
      mask("HQ CK"),mask("S7 HT"),{0,-1,1,1,2,-1},"SJ SA SK DJ DA D9 CK CA C8 S8 SQ HA DT HK D8 ST CT DQ CJ DK CQ S9 HQ H9 H8 HJ H7 C9 C7 D7");
    std::mt19937_64 rng(202612060945ULL);
    std::cout<<"PLAY_HEADER,analysis_seed,bid,initial_DD,actual,nonforced,forced,retrospective_regret_moves,loss_ge_2,known_single_world,known_world_regret,mean_vote_disagreements\n";
    for(int floor:{0,5,10}){
        Census z;Cohort q;int n_misere=0;
        for(int i=0;i<count;++i){
            auto deal_seed=rng(),analysis_seed=rng();auto d=table_deal(deal_seed,i%3);
            c::Auction a(d.leader,floor);unsigned steps=0;
            while(!a.finished){int b=c::bid_bot(a,d.hands[a.turn]);check(a.allowed(b),"illegal bid");a.say(b);check(++steps<60,"auction loop");}
            if(a.owner<0){++z.pass;continue;}
            int dec=a.owner,b=a.high;Mask twelve=d.hands[dec]|d.talon;
            Mask dead=c::discard_bot(twelve,b,analysis_seed);
            if(b==15){++z.misere;if(floor==0&&n_misere++<3)play_audit(d,dec,b,dead,analysis_seed,8);continue;}
            ++z.ordinary;int m=c::mode(b),l=c::level(b),threshold=19+4*(l-6);
            int strength=c::strength(twelve&~dead,m);
            z.preweak+=c::strength(d.hands[dec],m)<threshold;z.postweak+=strength<threshold;
            bool shorttrump=m<4&&std::popcount((twelve&~dead)&(Mask{255}<<(8*m)))<=1;z.shorttrump+=shorttrump;
            bool better=false;
            for(int j=b+1;j<=25;++j)if(a.contract_allowed(j)&&c::level(j)==l){
                auto alternative=c::discard_bot(twelve,j,analysis_seed);
                better|=c::strength(twelve&~alternative,c::mode(j))>strength;
            }
            z.better+=better;z.shortbetter+=shorttrump&&better;
            if(q.n>=dd_limit)continue;
            ++q.n;int actual=dd(d,dec,b,dead),best=actual,altbid=b;Mask altdead=dead;
            for(int j=b+1;j<=25;++j)if(a.contract_allowed(j)&&c::level(j)==l){
                auto alternative=c::discard_bot(twelve,j,analysis_seed);int value=dd(d,dec,j,alternative);
                if(value>best){best=value;altbid=j;altdead=alternative;}
            }
            q.under+=actual<l;q.alt_gain+=best>actual;q.alt_make+=actual<l&&best>=l;
            bool any_whist=false;for(int s=0;s<3;++s)if(s!=dec)any_whist|=c::whist_bot(d.hands[s],b);
            q.whist_n+=any_whist;q.whist_norm_impossible+=any_whist&&(10-actual<c::norm(l));
            int picked=-1,picked_dd=-1;Mask picked_dead=0;
            if(q.pickup_n<pick_limit){
                auto choice=pickup::choose_contract({twelve,0,allowed(a),(d.leader-dec+3)%3,analysis_seed,pickup::Policy::SuccessThenLevelV2},pickup::v2_bot_worlds);
                picked=choice.bid;picked_dead=choice.discard;picked_dd=dd(d,dec,picked,picked_dead);
                ++q.pickup_n;q.pickup_under+=picked_dd<c::level(picked);
                int old_short=std::max(0,l-actual),new_short=std::max(0,c::level(picked)-picked_dd);
                q.pickup_improved+=new_short<old_short;q.pickup_worse+=new_short>old_short;
            }
            std::cout<<"DEAL,"<<floor<<','<<deal_seed<<','<<analysis_seed<<','<<d.leader<<','<<dec<<','<<d.hands[0]<<','<<d.hands[1]<<','<<d.hands[2]<<','<<d.talon<<','<<b<<','<<dead<<','<<actual<<','<<altbid<<','<<altdead<<','<<best<<','<<picked<<','<<picked_dead<<','<<picked_dd<<'\n';
            if(floor==0&&q.n<=4)play_audit(d,dec,b,dead,analysis_seed,8);
        }
        std::cout<<"CENSUS,"<<floor<<','<<count<<','<<z.pass<<','<<z.misere<<','<<z.ordinary<<','<<z.preweak<<','<<z.postweak<<','<<z.shorttrump<<','<<z.better<<','<<z.shortbetter<<'\n';
        std::cout<<"DD_COHORT,"<<floor<<','<<q.n<<','<<q.under<<','<<q.alt_gain<<','<<q.alt_make<<','<<q.whist_n<<','<<q.whist_norm_impossible<<','<<q.pickup_n<<','<<q.pickup_under<<','<<q.pickup_improved<<','<<q.pickup_worse<<'\n';
    }
}
