#include "table_game.hpp"
#include "deal_review.hpp"
#include "training.hpp"
#include "competitive.hpp"
#include <jni.h>
#include <sstream>
using namespace pref;
namespace {
void arr(std::ostream& o,const std::vector<int>& v){o<<'[';for(unsigned i=0;i<v.size();++i){if(i)o<<',';o<<v[i];}o<<']';}
}
static jstring state_impl(JNIEnv* env,jlong seed,jlong analysis,jint leader,jint mode,jlong discarded,jintArray path,jint samples,jboolean open,jint action,bool reviewOnly,bool fullOpen=false){
    try{
        if(!path||env->GetArrayLength(path)>30||samples<1||samples>512||mode< -1||mode>5||action<0||action>2||discarded<0||static_cast<std::uint64_t>(discarded)>~Mask{0})throw std::invalid_argument("invalid request");
        auto d=table_deal(static_cast<std::uint64_t>(seed),leader);Mask discard=static_cast<Mask>(discarded);
        std::ostringstream o;
        bool playing=mode>=0&&std::popcount(discard)==2;
        if(!playing){
            if(reviewOnly)throw std::invalid_argument("review requires a completed deal");
            if(discard||env->GetArrayLength(path)||action)throw std::invalid_argument("invalid preparation");
            Mask visible=d.hands[0]|(mode>=0?d.talon:0);
            o<<"{\"phase\":"<<(mode<0?0:1)<<",\"own\":"<<visible<<",\"talon\":"<<(mode>=0?d.talon:0)<<",\"order\":[";
            bool first=true;for(int c:d.own_order)if(visible&bit(c)){if(!first)o<<',';first=false;o<<c;}o<<']';
            if(fullOpen)o<<",\"hands\":["<<visible<<','<<d.hands[1]<<','<<d.hands[2]<<"],\"remaining\":["<<std::popcount(visible)<<",10,10]";
            o<<'}';
            return env->NewStringUTF(o.str().c_str());
        }
        std::vector<jint> raw(env->GetArrayLength(path));if(!raw.empty())env->GetIntArrayRegion(path,0,raw.size(),raw.data());
        std::vector<int> moves(raw.begin(),raw.end());auto initial=table_contract(d,mode,discard);auto r=table_replay(initial,d.talon,moves);
        const auto& p=r.p;bool exposed=misere_exposed(open&&p.misere,leader,p.declarer,moves.size());
        bool done=!(p.hand[0]|p.hand[1]|p.hand[2]);int next=p.next();
        if(reviewOnly){if(!done)throw std::invalid_argument("review requires a completed deal");return env->NewStringUTF(review::json(d,initial.hand,discard,false).c_str());}
        o<<"{\"phase\":2,\"own\":"<<p.hand[0]<<",\"talon\":"<<d.talon<<",\"hands\":["<<p.hand[0]<<',';
        if(fullOpen||exposed)o<<p.hand[1]<<','<<p.hand[2];else o<<"null,null";
        o<<"],\"remaining\":["<<std::popcount(p.hand[0])<<','<<std::popcount(p.hand[1])<<','<<std::popcount(p.hand[2])<<"],\"tricks\":["<<r.tricks[0]<<','<<r.tricks[1]<<','<<r.tricks[2]<<"],\"next\":"<<next<<",\"leader\":"<<p.leader<<",\"lastLeader\":"<<r.last_leader<<",\"lastWinner\":"<<r.last_winner<<",\"legal\":"<<(next==0?legal(p):0)<<",\"done\":"<<(done?"true":"false")<<",\"exposed\":"<<(exposed?"true":"false")<<",\"table\":";
        arr(o,p.table);o<<",\"last\":";arr(o,r.last);o<<",\"order\":[";
        bool first=true;for(int c:d.own_order)if(p.hand[0]&bit(c)){if(!first)o<<',';first=false;o<<c;}
        o<<"],\"recommendation\":";
        int chosen=-1;WorldEstimate estimate;
        if(action&&!done&&(action==2||next==0)){
            auto x=fullOpen?open_training_information(r,discard):table_information(r,discard,exposed);
            std::mt19937_64 rng(static_cast<std::uint64_t>(analysis));for(unsigned i=0;i<moves.size();++i)rng();
            auto key=rng();auto policy=p.misere&&next==p.declarer?DecisionPolicy::Zero:DecisionPolicy::VoteThenMean;
            if(action==2&&std::has_single_bit(legal(p)))chosen=std::countr_zero(legal(p));
            else{estimate=world_estimates(x,samples,key,r.tricks[p.declarer],true);chosen=select_move(x,estimate.estimates,policy,r.tricks[p.declarer]);}
        }
        o<<chosen<<",\"analysisCount\":"<<estimate.worlds<<",\"analysisExact\":"<<(estimate.exact?"true":"false")<<",\"analysis\":[";
        first=true;if(action==1)for(auto m:estimate.estimates){if(!first)o<<',';first=false;o<<"{\"card\":"<<m.card<<",\"mean\":"<<m.mean<<",\"zero\":"<<m.zero<<",\"votes\":"<<m.votes<<'}';}
        o<<"]}";return env->NewStringUTF(o.str().c_str());
    }catch(const std::exception& e){auto cls=env->FindClass("java/lang/IllegalArgumentException");if(cls)env->ThrowNew(cls,e.what());return nullptr;}
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_state(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jint mode,jlong discarded,jintArray path,jint samples,jboolean open,jint action){
    return state_impl(env,seed,analysis,leader,mode,discarded,path,samples,open,action,false);
}
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_trainingReview(JNIEnv* env,jclass,jlong seed,jint leader,jint mode,jlong discarded,jintArray path){
    return state_impl(env,seed,0,leader,mode,discarded,path,1,false,0,true);
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_openTrainingState(JNIEnv* env,jclass,jlong seed,jlong analysis,jint leader,jint mode,jlong discarded,jintArray path,jint samples,jint action){
    return state_impl(env,seed,analysis,leader,mode,discarded,path,samples,false,action,false,true);
}

// Explicit archived distributions are accepted only by open-card training.
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_DealArchive_replay(
    JNIEnv* env,jclass,jlongArray hands,jintArray two,jint leader,jint declarer,
    jint mode,jint profile,jlong discard,jintArray history,jboolean advise){
    try{
        if(!hands||env->GetArrayLength(hands)!=3||!two||env->GetArrayLength(two)!=2||
           !history||env->GetArrayLength(history)>30||leader<0||leader>=3||
           profile<0||profile>2||mode< -1||mode>5||discard<0||std::uint64_t(discard)>~Mask{0}||
           (mode<0?declarer!=-1:(declarer<0||declarer>=3)))
            throw std::invalid_argument("invalid archived position");
        std::array<jlong,3> raw{};
        std::array<jint,2> talon{};
        env->GetLongArrayRegion(hands,0,3,raw.data());
        env->GetIntArrayRegion(two,0,2,talon.data());
        if(talon[0]<0||talon[0]>=32||talon[1]<0||talon[1]>=32||talon[0]==talon[1])
            throw std::invalid_argument("invalid archived talon");
        TableDeal d;d.leader=leader;d.talon=bit(talon[0])|bit(talon[1]);
        d.own_order.resize(10);
        d.own_order.insert(d.own_order.end(),talon.begin(),talon.end());
        Mask seen=0;
        for(int i=0;i<3;++i){
            if(raw[i]<0||std::uint64_t(raw[i])>~Mask{0})throw std::invalid_argument("invalid archived hand");
            d.hands[i]=Mask(raw[i]);
            if(std::popcount(d.hands[i])!=10||(seen&d.hands[i]))throw std::invalid_argument("invalid archived deck");
            seen|=d.hands[i];
        }
        std::vector<jint> moves(env->GetArrayLength(history));
        if(!moves.empty())env->GetIntArrayRegion(history,0,moves.size(),moves.data());
        Position p;
        std::array<int,3> tricks{};
        std::vector<int> actors,last;
        Mask available=0;
        int talon_card=-1,last_leader=-1,recommendation=-1;
        WorldEstimate estimate;
        if(mode<0){
            if(seen&d.talon)throw std::invalid_argument("invalid archived raspas deck");
            auto r=competitive::raspas(d,static_cast<competitive::Convention>(profile));
            for(int card:moves){actors.push_back(r.p.next());competitive::play_raspas(r,card);}
            p=r.p;tricks=r.tricks;available=competitive::legal_raspas(r);
            last=r.last;last_leader=r.last_leader;
            const auto trick=moves.size()/3;
            if(!competitive::rostov(r.convention)&&trick<r.talon.size())talon_card=r.talon[trick];
            if(advise&&available)recommendation=competitive::raspas_bot(competitive::raspas_view(r));
        }else{
            p.hand=d.hands;p.leader=leader;p.declarer=declarer;
            p.trump=std::min(mode,no_trump);p.misere=mode==5;validate(p);
            for(int card:moves){
                if(card<0||card>=32)throw std::invalid_argument("invalid archived card");
                actors.push_back(p.next());bool completes=p.table.size()==2;
                if(completes){last=p.table;last.push_back(card);last_leader=p.leader;}
                p=play(p,card).first;
                if(completes)++tricks[p.leader];
            }
            available=legal(p);
            if(advise&&available){
                if(std::has_single_bit(available))recommendation=std::countr_zero(available);
                else{
                    TableReplay position;position.p=p;position.tricks=tricks;
                    auto info=open_training_information(position,Mask(discard));
                    auto policy=p.misere&&p.next()==p.declarer?DecisionPolicy::Zero:DecisionPolicy::VoteThenMean;
                    estimate=world_estimates(info,1,0,tricks[p.declarer],true);
                    recommendation=select_move(info,estimate.estimates,policy,tricks[p.declarer]);
                }
            }
        }
        std::ostringstream out;
        out<<"{\"phase\":2,\"next\":"<<p.next()<<",\"leader\":"<<p.leader<<",\"legal\":"<<available
           <<",\"done\":"<<(available?"false":"true")<<",\"own\":"<<p.hand[0]<<",\"hands\":["
           <<p.hand[0]<<','<<p.hand[1]<<','<<p.hand[2]<<"],\"tricks\":["
           <<tricks[0]<<','<<tricks[1]<<','<<tricks[2]<<"],\"remaining\":["
           <<std::popcount(p.hand[0])<<','<<std::popcount(p.hand[1])<<','<<std::popcount(p.hand[2])
           <<"],\"talonCard\":"<<talon_card<<",\"lastLeader\":"<<last_leader<<",\"lastWinner\":"<<p.leader
           <<",\"recommendation\":"<<recommendation<<",\"analysisCount\":"<<estimate.worlds
           <<",\"analysisExact\":"<<(estimate.exact?"true":"false")<<",\"analysis\":[";
        bool first=true;
        for(auto result:estimate.estimates){
            if(!first)out<<',';first=false;
            out<<"{\"card\":"<<result.card<<",\"mean\":"<<result.mean<<",\"zero\":"<<result.zero<<",\"votes\":"<<result.votes<<'}';
        }
        out<<"],\"table\":";arr(out,p.table);out<<",\"last\":";arr(out,last);
        out<<",\"actors\":";arr(out,actors);out<<'}';
        return env->NewStringUTF(out.str().c_str());
    }catch(const std::exception& e){
        if(auto cls=env->FindClass("java/lang/IllegalArgumentException"))env->ThrowNew(cls,e.what());
        return nullptr;
    }
}
