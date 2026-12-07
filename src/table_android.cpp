#include "table_game.hpp"
#include "deal_review.hpp"
#include "training.hpp"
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
            auto key=rng();auto policy=p.misere&&next==p.declarer?DecisionPolicy::Zero:DecisionPolicy::Vote;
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
