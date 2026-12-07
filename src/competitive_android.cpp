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
// A fixed provisional eight-world look preserves deterministic replay across UI settings.
pickup::ContractChoice bot_contract(pickup::Request request){
    static std::mutex lock;
    static std::optional<pickup::Request> previous;
    static pickup::ContractChoice choice;
    std::lock_guard<std::mutex> guard(lock);
    if(!previous||*previous!=request){auto result=pickup::choose_contract(request,8);choice=result;previous=request;}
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
void visible(std::ostream& o,const Position& p,bool exposed,int dec){
    o<<",\"hands\":["<<p.hand[0];
    for(int i=1;i<3;++i){o<<',';if(exposed&&i!=dec)o<<p.hand[i];else o<<"null";}o<<"],\"remaining\":[";
    for(int i=0;i<3;++i){if(i)o<<',';o<<std::popcount(p.hand[i]);}o<<']';
}
void playing(std::ostream& o,const Position& p,const std::array<int,3>& tricks,const std::vector<int>& last,int lastLeader,int lastWinner,Mask legalHuman,bool done,bool exposed,int dec){
    visible(o,p,exposed,dec);
    o<<",\"tricks\":";array(o,tricks);
    o<<",\"leader\":"<<p.leader<<",\"lastLeader\":"<<lastLeader<<",\"lastWinner\":"<<lastWinner<<",\"legal\":"<<legalHuman
     <<",\"done\":"<<(done?"true":"false")<<",\"exposed\":"<<(exposed?"true":"false")<<",\"table\":";array(o,p.table);o<<",\"last\":";array(o,last);
}
}
static jstring profile_impl(JNIEnv* env,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint samples,jboolean open,jint action,jint profile,jint streak,jintArray mountain,bool reviewOnly,bool allowUnplayed,bool modernPolicy){
    try{
        if(samples<1||samples>512||action<0||action>2||discarded<0||static_cast<std::uint64_t>(discarded)>~Mask{0}||declared< -1||declared>25)throw std::invalid_argument("invalid request");
        if(profile<0||profile>2||streak<0||streak>2)throw std::invalid_argument("invalid convention");
        auto convention=static_cast<c::Convention>(profile);auto heap=ints(env,mountain,3);
        if(heap.size()!=3||std::any_of(heap.begin(),heap.end(),[](int v){return v<0;}))throw std::invalid_argument("invalid mountain");
        std::array<int,3> hills{heap[0],heap[1],heap[2]};
        auto bids=ints(env,auction,60),whists=ints(env,defence,2),moves=ints(env,history,30);
        auto d=table_deal(static_cast<std::uint64_t>(seed),leader);
        c::Auction a(leader,c::leningrad(convention)?5*streak:0);std::array<int,3> calls{-2,-2,-2};
        for(int b:bids){calls[a.turn]=b;a.say(b);}
        std::ostringstream o;Mask dead=static_cast<Mask>(discarded);
        auto finish=[&](){if(reviewOnly)throw std::invalid_argument("review requires a completed deal");o<<'}';return env->NewStringUTF(o.str().c_str());};
        auto order=[&](Mask own){o<<",\"order\":[";bool first=true;for(int card:d.own_order)if(own&bit(card)){if(!first)o<<',';first=false;o<<card;}o<<']';};
        if(!a.finished){
            if(dead||declared!=-1||!whists.empty()||!moves.empty())throw std::invalid_argument("premature contract");
            std::vector<int> choices;for(int b=-1;b<=25;++b)if(a.allowed(b))choices.push_back(b);
            view(o,0,d.hands[0],0,a.turn,a.high,a.owner,choices,calls,(action==2||(action==1&&a.turn==0))?c::bid_bot(a,d.hands[a.turn]):-2);
            order(d.hands[0]);return finish();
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
            playing(o,r.p,r.tricks,r.last,r.last_leader,r.last_winner,r.p.next()==0?c::legal_raspas(r):0,done,false,-1);
            if(done)ledger(o,c::raspas_settlement(r,streak,hills));o<<",\"analysisCount\":0,\"analysisExact\":false,\"analysis\":[]";order(r.p.hand[0]);
            return finish();
        }
        int dec=a.owner,b=a.high;
        if(dec==0){
            if(!dead){
                if(declared!=-1||!whists.empty()||!moves.empty())throw std::invalid_argument("premature declaration");
                view(o,1,d.hands[0]|d.talon,d.talon,0,b,dec,{},calls);
                if(action==2){
                    Mask allowed=0;for(int j=0;j<=c::last_bid;++j)if(a.contract_allowed(j))allowed|=bit(j);
                    auto choice=bot_contract({d.hands[0]|d.talon,0,allowed,leader,static_cast<std::uint64_t>(analysis)});
                    if(!a.contract_allowed(choice.bid))throw std::logic_error("illegal automatic declaration");
                    o<<",\"autoDiscard\":"<<choice.discard<<",\"autoBid\":"<<choice.bid;
                }
                order(d.hands[0]|d.talon);return finish();
            }
            if(std::popcount(dead)!=2||(dead&~(d.hands[0]|d.talon)))throw std::invalid_argument("invalid discard");
            if(declared<0){
                if(!whists.empty()||!moves.empty())throw std::invalid_argument("premature defence");
                std::vector<int> choices;for(int i=0;i<=25;++i)if(a.contract_allowed(i))choices.push_back(i);
                view(o,3,(d.hands[0]|d.talon)&~dead,d.talon,0,b,dec,choices,calls);
                if(action==2){
                    Mask allowed=0;for(int j:choices)allowed|=bit(j);
                    auto choice=bot_contract({d.hands[0]|d.talon,dead,allowed,leader,static_cast<std::uint64_t>(analysis)});
                    if(!a.contract_allowed(choice.bid)||choice.discard!=dead)throw std::logic_error("illegal automatic declaration");
                    o<<",\"autoDiscard\":"<<choice.discard<<",\"autoBid\":"<<choice.bid;
                }
                order((d.hands[0]|d.talon)&~dead);return finish();
            }
            if(!a.contract_allowed(declared))throw std::invalid_argument("contract below auction");
            b=declared;
        }else{
            if(dead||declared!=-1)throw std::invalid_argument("opponent discard is private");
            if(modernPolicy){
                Mask allowed=0;for(int j=0;j<=c::last_bid;++j)if(a.contract_allowed(j))allowed|=bit(j);
                auto choice=bot_contract({d.hands[dec]|d.talon,0,allowed,(leader-dec+3)%3,static_cast<std::uint64_t>(analysis)});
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
                o<<",\"whistMask\":"<<whistMask;order(initial.hand[0]);return finish();
            }
            if(!whistMask){
                if(!moves.empty())throw std::invalid_argument("unwhisted game already settled");
                if(reviewOnly){if(!allowUnplayed)throw std::invalid_argument("unplayed review disabled");return env->NewStringUTF(review::json(d,initial.hand,dead,true).c_str());}
                view(o,5,initial.hand[0],d.talon,0,b,dec,{},calls);
                o<<",\"done\":true,\"unplayed\":true,\"whistMask\":0,\"tricks\":[0,0,0]";
                ledger(o,c::settlement(dec,b,0,{},false,convention));order(initial.hand[0]);return finish();
            }
        }
        auto r=table_replay(initial,d.talon,moves);const auto& p=r.p;bool done=!(p.hand[0]|p.hand[1]|p.hand[2]);
        if(reviewOnly){if(!done)throw std::invalid_argument("review requires a completed deal");return env->NewStringUTF(review::json(d,initial.hand,dead,false).c_str());}
        bool exposed=misere_exposed(open&&p.misere,leader,dec,moves.size());
        int card=-2;WorldEstimate estimate;
        if(action&&!done&&(action==2||p.next()==0)){
            auto x=table_information(r,dead,exposed);std::mt19937_64 rng(static_cast<std::uint64_t>(analysis));for(unsigned i=0;i<moves.size();++i)rng();
            auto key=rng();auto policy=p.misere&&p.next()==dec?DecisionPolicy::Zero:DecisionPolicy::Vote;
            if(action==2&&std::has_single_bit(legal(p)))card=std::countr_zero(legal(p));
            else{estimate=world_estimates(x,samples,key,r.tricks[dec],true);card=select_move(x,estimate.estimates,policy,r.tricks[dec]);}
        }
        view(o,2,p.hand[0],d.talon,p.next(),b,dec,{},calls,card);
        o<<",\"whistMask\":"<<whistMask;
        playing(o,p,r.tricks,r.last,r.last_leader,r.last_winner,p.next()==0?legal(p):0,done,exposed,dec);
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
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_profileReviewVersioned(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jintArray auction,jlong discarded,jint declared,jintArray defence,jintArray history,jint profile,jint streak,jintArray mountain,jboolean allowUnplayed,jboolean modernPolicy){
    return profile_impl(env,seed,analysis,leader,auction,discarded,declared,defence,history,1,false,0,profile,streak,mountain,true,allowUnplayed,modernPolicy);
}
