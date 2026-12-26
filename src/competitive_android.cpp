#include "competitive.hpp"
#include "pickup_advice.hpp"
#include <mutex>
#include <optional>
#include "deal_review.hpp"
#include "training.hpp"
#include <jni.h>
#include <sstream>
using namespace pref;
namespace {
namespace c=competitive;
// Cache by actor-local request alone; never by private deal seed or opponents.
// Fixed per-policy budgets preserve replay across UI settings. V1 is historical.
pickup::ContractChoice bot_contract(pickup::Request request){
    static std::mutex lock;
    static std::optional<pickup::Request> previous;
    static pickup::ContractChoice choice;
    std::lock_guard<std::mutex> guard(lock);
    if(!previous||*previous!=request){auto result=pickup::choose_contract(request,request.policy==pickup::Policy::SuccessThenLevelV2?pickup::v2_bot_worlds:pickup::v1_bot_worlds);choice=result;previous=request;}
    return choice;
}
std::vector<int> ints(JNIEnv* env,jintArray arr,unsigned limit){
    if(!arr||unsigned(env->GetArrayLength(arr))>limit)throw std::invalid_argument("invalid history");
    std::vector<jint> v(env->GetArrayLength(arr));if(!v.empty())env->GetIntArrayRegion(arr,0,v.size(),v.data());return {v.begin(),v.end()};
}
template<class T> void array(std::ostream& o,const T& a){o<<'[';bool first=true;for(auto v:a){if(!first)o<<',';first=false;o<<v;}o<<']';}
void ledger(std::ostream& o,const c::Ledger& l){
    o<<",\"settlement\":{\"pool\":";array(o,l.pool);o<<",\"mountain\":";array(o,l.mountain);o<<",\"whists\":[";
    for(int i=0;i<3;++i){if(i)o<<',';array(o,l.whists[i]);}o<<"]}";
}
void view(std::ostream& o,int phase,Mask own,Mask talon,int next,int bid,int dec,const std::vector<int>& allowed,const std::array<int,3>& calls,int recommend=-2){
    o<<"{\"phase\":"<<phase<<",\"own\":"<<own<<",\"talon\":"<<talon<<",\"next\":"<<next<<",\"bid\":"<<bid<<",\"declarer\":"<<dec
      <<",\"mode\":"<<(bid>=0?c::mode(bid):-1)<<",\"level\":"<<(bid>=0?c::level(bid):0)<<",\"recommendation\":"<<recommend<<",\"allowed\":";array(o,allowed);
    o<<",\"calls\":";array(o,calls);
}
void visible(std::ostream& o,const std::array<Mask,3>& hands,bool exposed,int dec,bool fullOpen){
    o<<",\"hands\":["<<hands[0];
    for(int i=1;i<3;++i){o<<',';if(fullOpen||(exposed&&i!=dec))o<<hands[i];else o<<"null";}o<<"],\"remaining\":[";
    for(int i=0;i<3;++i){if(i)o<<',';o<<std::popcount(hands[i]);}o<<']';
}
void playing(std::ostream& o,const Position& p,const std::array<int,3>& tricks,const std::vector<int>& last,int lastLeader,int lastWinner,Mask legalHuman,bool done,bool exposed,int dec,bool fullOpen){
    visible(o,p.hand,exposed,dec,fullOpen);
    o<<",\"tricks\":";array(o,tricks);
    o<<",\"leader\":"<<p.leader<<",\"lastLeader\":"<<lastLeader<<",\"lastWinner\":"<<lastWinner<<",\"legal\":"<<legalHuman
     <<",\"done\":"<<(done?"true":"false")<<",\"exposed\":"<<(exposed?"true":"false")<<",\"table\":";array(o,p.table);o<<",\"last\":";array(o,last);
}
}
static jstring profile_impl(JNIEnv* env,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint samples,jboolean open,jint action,jint profile,jint streak,jintArray mountain,bool reviewOnly,bool allowUnplayed,int opponentPolicy,bool fullOpen=false,jlongArray suppliedHands=nullptr,jintArray suppliedTalon=nullptr){

    try{
        if(samples<1||samples>512||action<0||action>2||discarded<0||static_cast<std::uint64_t>(discarded)>~Mask{0}||declared< -1||declared>25)throw std::invalid_argument("invalid request");
        if(profile<0||profile>2||streak<0||streak>2||opponentPolicy<0||opponentPolicy>2)throw std::invalid_argument("invalid convention");
        auto convention=static_cast<c::Convention>(profile);auto heap=ints(env,mountain,3);
        if(heap.size()!=3||std::any_of(heap.begin(),heap.end(),[](int v){return v<0;}))throw std::invalid_argument("invalid mountain");
        std::array<int,3> hills{heap[0],heap[1],heap[2]};
        auto bids=ints(env,auction,60),whists=ints(env,defence,2),moves=ints(env,history,30);
        auto d=table_deal(static_cast<std::uint64_t>(seed),leader);
        if(suppliedHands){
            if(env->GetArrayLength(suppliedHands)!=3)throw std::invalid_argument("three auction hands required");
            auto talon=ints(env,suppliedTalon,2);
            if(talon.size()!=2||talon[0]<0||talon[0]>=32||talon[1]<0||talon[1]>=32||talon[0]==talon[1])
                throw std::invalid_argument("invalid training talon");
            std::array<jlong,3> hands{};
            env->GetLongArrayRegion(suppliedHands,0,hands.size(),hands.data());
            d.talon=bit(talon[0])|bit(talon[1]);
            Mask seen=d.talon;
            for(int i=0;i<3;i++){
                if(hands[i]<0||static_cast<std::uint64_t>(hands[i])>~Mask{0}||
                    std::popcount(Mask(hands[i]))!=10||(seen&Mask(hands[i])))
                    throw std::invalid_argument("invalid training auction deck");
                d.hands[i]=Mask(hands[i]);seen|=d.hands[i];
            }
            d.own_order.clear();
            for(Mask hand=d.hands[0];hand;hand&=hand-1)d.own_order.push_back(std::countr_zero(hand));
            d.own_order.insert(d.own_order.end(),talon.begin(),talon.end());
        }
        c::Auction a(leader,c::leningrad(convention)?5*streak:0);std::array<int,3> calls{-2,-2,-2};
        for(int b:bids){calls[a.turn]=b;a.say(b);}
        std::ostringstream o;Mask dead=static_cast<Mask>(discarded);
        auto finish=[&](){if(reviewOnly)throw std::invalid_argument("review requires a completed deal");o<<'}';return env->NewStringUTF(o.str().c_str());};
        auto order=[&](Mask own){o<<",\"order\":[";bool first=true;for(int card:d.own_order)if(own&bit(card)){if(!first)o<<',';first=false;o<<card;}o<<']';};
        auto preparation=[&](const std::array<Mask,3>& hands){
            if(fullOpen)visible(o,hands,false,-1,true);
            order(hands[0]);
            return finish();
        };
        if(!a.finished){
            if(dead||declared!=-1||!whists.empty()||!moves.empty())throw std::invalid_argument("premature contract");
            std::vector<int> choices;for(int b=-1;b<=25;++b)if(a.allowed(b))choices.push_back(b);
            view(o,0,d.hands[0],0,a.turn,a.high,a.owner,choices,calls,(action==2||(action==1&&a.turn==0))?c::bid_bot(a,d.hands[a.turn]):-2);
            return preparation(d.hands);
        }
        if(a.owner<0){
            if(dead||declared!=-1||!whists.empty())throw std::invalid_argument("raspas cannot have contract");
            auto r=c::raspas(d,convention);for(int card:moves)c::play_raspas(r,card);
            bool done=r.played==30;
            if(reviewOnly){if(!done)throw std::invalid_argument("review requires a completed passout");return env->NewStringUTF(review::json(d,d.hands,0,false).c_str());}
            unsigned trick=r.played/3;Mask shown=c::rostov(convention)?0:trick==0?bit(r.talon[0]):d.talon;
            int card=action&&!done&&(action==2||r.p.next()==0)?c::raspas_bot(c::raspas_view(r)):-2;
            view(o,2,r.p.hand[0],shown,r.p.next(),-1,-1,{},calls,card);
            o<<",\"raspas\":true,\"talonCard\":"<<(!c::rostov(convention)&&trick<2?r.talon[trick]:-1)<<",\"whistMask\":0";
            playing(o,r.p,r.tricks,r.last,r.last_leader,r.last_winner,r.p.next()==0?c::legal_raspas(r):0,done,false,-1,fullOpen);
            if(done)ledger(o,c::raspas_settlement(r,streak,hills));o<<",\"analysisCount\":0,\"analysisExact\":false,\"analysis\":[]";order(r.p.hand[0]);
            return finish();
        }
        int dec=a.owner,b=a.high;
        if(dec==0){
            std::vector<int> choices;
            if(declared<0)for(int i=0;i<=c::last_bid;++i)if(a.contract_allowed(i))choices.push_back(i);
            auto hands=d.hands;
            hands[0]|=d.talon;
            if(!dead){
                if(declared!=-1||!whists.empty()||!moves.empty())throw std::invalid_argument("premature declaration");
                view(o,1,hands[0],d.talon,0,b,dec,choices,calls);
                return preparation(hands);
            }
            if(std::popcount(dead)!=2||(dead&~hands[0]))throw std::invalid_argument("invalid discard");
            hands[0]&=~dead;
            if(declared<0){
                if(!whists.empty()||!moves.empty())throw std::invalid_argument("premature defence");
                view(o,3,hands[0],d.talon,0,b,dec,choices,calls);
                return preparation(hands);
            }
            if(!a.contract_allowed(declared))throw std::invalid_argument("contract below auction");
            b=declared;
        }else{
            if(dead||declared!=-1)throw std::invalid_argument("opponent discard is private");
            if(opponentPolicy!=0){
                Mask allowed=0;for(int j=0;j<=c::last_bid;++j)if(a.contract_allowed(j))allowed|=bit(j);
                auto choice=bot_contract({d.hands[dec]|d.talon,0,allowed,(leader-dec+3)%3,static_cast<std::uint64_t>(analysis),
                    opponentPolicy==2?pickup::Policy::SuccessThenLevelV2:pickup::Policy::RiskFirstV1});
                b=choice.bid;dead=choice.discard;
                if(!a.contract_allowed(b))throw std::logic_error("bot chose illegal contract");
            }else dead=c::discard_bot(d.hands[dec]|d.talon,b,static_cast<std::uint64_t>(analysis));
        }
        auto initial=c::contract(d,dec,b,dead);unsigned whistMask=0;
        if(b==c::misere_bid){if(!whists.empty())throw std::invalid_argument("misere has no whist auction");}
        else{
            for(unsigned i=0;i<whists.size();++i){if(whists[i]!=0&&whists[i]!=1)throw std::invalid_argument("invalid whist");if(whists[i])whistMask|=1u<<((dec+1+i)%3);}
            if(whists.size()<2){
                if(!moves.empty())throw std::invalid_argument("premature play");
                int next=(dec+1+whists.size())%3;
                view(o,4,initial.hand[0],d.talon,next,b,dec,{0,1},calls,(action==2||(action==1&&next==0))?int(c::whist_bot(initial.hand[next],b)):-2);
                o<<",\"whistMask\":"<<whistMask;return preparation(initial.hand);
            }
            if(!whistMask){
                if(!moves.empty())throw std::invalid_argument("unwhisted game already settled");
                if(reviewOnly){if(!allowUnplayed)throw std::invalid_argument("unplayed review disabled");return env->NewStringUTF(review::json(d,initial.hand,dead,true).c_str());}
                view(o,5,initial.hand[0],d.talon,0,b,dec,{},calls);
                o<<",\"done\":true,\"unplayed\":true,\"whistMask\":0,\"tricks\":[0,0,0]";
                ledger(o,c::settlement(dec,b,0,{},false,convention));return preparation(initial.hand);
            }
        }
        auto r=table_replay(initial,d.talon,moves);const auto& p=r.p;bool done=!(p.hand[0]|p.hand[1]|p.hand[2]);
        if(reviewOnly){if(!done)throw std::invalid_argument("review requires a completed deal");return env->NewStringUTF(review::json(d,initial.hand,dead,false).c_str());}
        bool exposed=misere_exposed(open&&p.misere,leader,dec,moves.size());
        int card=-2;WorldEstimate estimate;
        if(action&&!done&&(action==2||p.next()==0)){
            auto x=fullOpen?open_training_information(r,dead):table_information(r,dead,exposed);
            std::mt19937_64 rng(static_cast<std::uint64_t>(analysis));for(unsigned i=0;i<moves.size();++i)rng();
            auto key=rng();auto policy=p.misere&&p.next()==dec?DecisionPolicy::Zero:DecisionPolicy::VoteThenMean;
            if(action==2&&std::has_single_bit(legal(p)))card=std::countr_zero(legal(p));
            else{estimate=world_estimates(x,samples,key,r.tricks[dec],true);card=select_move(x,estimate.estimates,policy,r.tricks[dec]);}
        }
        view(o,2,p.hand[0],d.talon,p.next(),b,dec,{},calls,card);
        o<<",\"whistMask\":"<<whistMask;
        playing(o,p,r.tricks,r.last,r.last_leader,r.last_winner,p.next()==0?legal(p):0,done,exposed,dec,fullOpen);
        if(done)ledger(o,c::settlement(dec,b,whistMask,r.tricks,true,convention));
        o<<",\"order\":[";bool first=true;for(int i:d.own_order)if(p.hand[0]&bit(i)){if(!first)o<<',';first=false;o<<i;}o<<"],\"analysisCount\":"<<estimate.worlds<<",\"analysisExact\":"<<(estimate.exact?"true":"false")<<",\"analysis\":[";
        first=true;if(action==1)for(auto m:estimate.estimates){if(!first)o<<',';first=false;o<<"{\"card\":"<<m.card<<",\"mean\":"<<m.mean<<",\"zero\":"<<m.zero<<",\"votes\":"<<m.votes<<'}';}
        o<<']';return finish();
    }catch(const std::exception& e){auto cls=env->FindClass("java/lang/IllegalArgumentException");if(cls)env->ThrowNew(cls,e.what());return nullptr;}
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_profileState(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint samples,jboolean open,jint action,jint profile,jint streak,jintArray mountain){
    return profile_impl(env,seed,analysis,leader,auction,discarded,declared,defence,history,samples,open,action,profile,streak,mountain,false,false,true);
}
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_profileReview(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint profile,jint streak,jintArray mountain,jboolean allowUnplayed){
    return profile_impl(env,seed,analysis,leader,auction,discarded,declared,defence,history,1,false,0,profile,streak,mountain,true,allowUnplayed,true);
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_profileStateVersioned(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint samples,jboolean open,jint action,jint profile,jint streak,jintArray mountain,jboolean modernPolicy){
    return profile_impl(env,seed,analysis,leader,auction,discarded,declared,defence,history,samples,open,action,profile,streak,mountain,false,false,modernPolicy);
}
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_openTrainingAuctionState(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint samples,jint action,jint profile,jint streak,jintArray mountain){
    return profile_impl(env,seed,analysis,leader,auction,discarded,declared,defence,history,samples,false,action,profile,streak,mountain,false,false,true,true);
}
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_profileReviewVersioned(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint profile,jint streak,jintArray mountain,jboolean allowUnplayed,jboolean modernPolicy){
    return profile_impl(env,seed,analysis,leader,auction,discarded,declared,defence,history,1,false,0,profile,streak,mountain,true,allowUnplayed,modernPolicy);
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_profileStatePolicy(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint samples,jboolean open,jint action,jint profile,jint streak,jintArray mountain,jint policy,jboolean fullOpen){
    return profile_impl(env,seed,analysis,leader,auction,discarded,declared,defence,history,samples,open,action,profile,streak,mountain,false,false,policy,fullOpen);
}
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_profileReviewPolicy(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint profile,jint streak,jintArray mountain,jboolean allowUnplayed,jint policy){
    return profile_impl(env,seed,analysis,leader,auction,discarded,declared,defence,history,1,false,0,profile,streak,mountain,true,allowUnplayed,policy);
}

static jstring training_auction_impl(JNIEnv* env,jlongArray hands,jintArray talon,
    jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,
    jint samples,jboolean fullOpen,jint action,jint profile,jboolean reviewOnly,int policy){
    if(!hands||!talon){
        if(auto cls=env->FindClass("java/lang/IllegalArgumentException"))env->ThrowNew(cls,"training auction requires a full deck");
        return nullptr;
    }
    auto mountain=env->NewIntArray(3);
    if(!mountain)return nullptr;
    return profile_impl(env,0,analysis,leader,auction,discarded,declared,defence,history,samples,false,action,profile,0,
        mountain,reviewOnly,true,policy,fullOpen,hands,talon);
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TrainingAuction_state(JNIEnv* env,jclass,jlongArray hands,jintArray talon,
    jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,
    jint samples,jboolean fullOpen,jint action,jint profile,jboolean reviewOnly){
    return training_auction_impl(env,hands,talon,analysis,leader,auction,discarded,declared,defence,history,samples,fullOpen,action,profile,reviewOnly,1);
}
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TrainingAuction_statePolicy(JNIEnv* env,jclass,jlongArray hands,jintArray talon,
    jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,
    jint samples,jboolean fullOpen,jint action,jint profile,jboolean reviewOnly,jint policy){
    return training_auction_impl(env,hands,talon,analysis,leader,auction,discarded,declared,defence,history,samples,fullOpen,action,profile,reviewOnly,policy);
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_DealArchive_validateExplicitAuction(JNIEnv* env,jclass,
    jint first,jint declarer,jint mode,jint profile,jint level,jint bid,jintArray auction,jintArray defence,
    jintArray taken,jboolean unplayed){
    try{
        const auto a=c::replay_auction(first,ints(env,auction,60));
        const auto whists=ints(env,defence,2), totals=ints(env,taken,3);
        if(profile<0||profile>2||totals.size()!=3||
            std::any_of(totals.begin(),totals.end(),[](int n){return n<0||n>10;})||
            totals[0]+totals[1]+totals[2]!=(unplayed?0:10)||!a.finished||a.owner!=declarer)
            throw std::invalid_argument("invalid terminal training auction");
        auto convention=static_cast<c::Convention>(profile);
        std::array<int,3> tricks{totals[0],totals[1],totals[2]};
        c::Ledger score;
        if(declarer<0){
            if(mode!=-1||level!=0||bid!=-1||!whists.empty()||unplayed)
                throw std::invalid_argument("invalid archived passout");
            c::Raspas r;r.tricks=tricks;r.convention=convention;
            score=c::raspas_settlement(r);
        }else{
            if(!a.contract_allowed(bid)||mode!=c::mode(bid)||level!=c::level(bid)||
                whists.size()!=(mode==5?0:2)||std::any_of(whists.begin(),whists.end(),[](int n){return n!=0&&n!=1;}))
                throw std::invalid_argument("invalid archived contract or defence");
            unsigned participants=0;
            for(unsigned i=0;i<whists.size();++i)participants|=whists[i]<<((declarer+1+i)%3);
            if(bool(unplayed)!=(mode!=5&&participants==0))throw std::invalid_argument("invalid archived play status");
            score=c::settlement(declarer,bid,participants,tricks,!unplayed,convention);
        }
        std::ostringstream result;
        result<<"{\"pool\":";array(result,score.pool);
        result<<",\"mountain\":";array(result,score.mountain);
        result<<",\"whists\":[";for(int i=0;i<3;++i){if(i)result<<',';array(result,score.whists[i]);}
        result<<"]}";
        return env->NewStringUTF(result.str().c_str());
    }catch(const std::exception& e){
        if(auto cls=env->FindClass("java/lang/IllegalArgumentException"))env->ThrowNew(cls,e.what());
        return nullptr;
    }
}
