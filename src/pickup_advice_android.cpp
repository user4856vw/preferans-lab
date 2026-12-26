#include "pickup_advice.hpp"
#include <jni.h>
#include <sstream>
#include <stdexcept>
using namespace pref;
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TableActivity_pickupAdvice(
    JNIEnv* env,jclass,jlong twelve,jlong required,jlong allowed,jint leader,jlong analysis,jint samples,jobject cancel){
    try{
        auto valid=[](jlong x){return x>=0&&static_cast<std::uint64_t>(x)<=~Mask{0};};
        if(!valid(twelve)||!valid(required)||!valid(allowed)||!cancel||samples<1||samples>128)
            throw std::invalid_argument("invalid pickup advice request");
        jclass cls=env->GetObjectClass(cancel);
        jmethodID get=env->GetMethodID(cls,"get","()Z");
        if(!get)return nullptr;
        auto cancelled=[&](){return env->CallBooleanMethod(cancel,get)==JNI_TRUE||env->ExceptionCheck();};
        if(cancelled())return nullptr;
        const pickup::Request request{static_cast<Mask>(twelve),static_cast<Mask>(required),static_cast<Mask>(allowed),leader,static_cast<std::uint64_t>(analysis),pickup::Policy::SuccessThenLevelV2};
        pickup::Search search(request);
        auto result=search.advance(samples,cancelled);
        if(cancelled())return nullptr;
        const auto choice=pickup::recommend_contract(request,result);
        std::ostringstream o;
        o<<"{\"worlds\":"<<result.worlds<<",\"uniqueWorlds\":"<<result.unique_worlds
         <<",\"policy\":\"pickup-success-then-level-v2\",\"legalDiscards\":"<<result.legal_discards
         <<",\"recommendedDiscard\":"<<choice.discard<<",\"recommendedBid\":"<<choice.bid
         <<",\"successes\":"<<choice.successes
         <<",\"candidateKeys\":"<<result.candidate_keys<<",\"ddRequests\":"<<result.dd_requests<<",\"rows\":[";
        bool first=true;
        for(auto& r:result.rows){
            if(!first)o<<',';first=false;
            o<<"{\"mode\":"<<r.mode<<",\"discard\":"<<r.discard<<",\"histogram\":[";
            for(int i=0;i<=10;++i){if(i)o<<',';o<<r.histogram[i];}o<<"]}";
        }
        o<<"]}";return env->NewStringUTF(o.str().c_str());
    }catch(const std::exception& e){
        if(!env->ExceptionCheck()){auto cls=env->FindClass("java/lang/IllegalArgumentException");if(cls)env->ThrowNew(cls,e.what());}
        return nullptr;
    }
}
