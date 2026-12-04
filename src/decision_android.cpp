#include "decision_control.hpp"
#include <jni.h>
#include <memory>
#include <mutex>
#include <unordered_map>
using namespace pref;
namespace {
std::mutex registry_lock;
std::unordered_map<jlong,std::shared_ptr<DecisionControl>> registry;
jlong next_id=1;
thread_local std::shared_ptr<DecisionControl> attached;
std::shared_ptr<DecisionControl> lookup(jlong id){
    std::lock_guard<std::mutex> lock(registry_lock);
    auto i=registry.find(id);return i==registry.end()?nullptr:i->second;
}
}
extern "C" JNIEXPORT jlong JNICALL Java_org_preferanslab_NativeDecision_create(JNIEnv* env,jclass){
    try{std::lock_guard<std::mutex> lock(registry_lock);auto id=next_id++;registry.emplace(id,std::make_shared<DecisionControl>());return id;}
    catch(const std::exception& e){auto cls=env->FindClass("java/lang/IllegalStateException");if(cls)env->ThrowNew(cls,e.what());return 0;}
}
extern "C" JNIEXPORT void JNICALL Java_org_preferanslab_NativeDecision_cancelNative(JNIEnv*,jclass,jlong id){if(auto c=lookup(id))c->cancel();}
extern "C" JNIEXPORT jlong JNICALL Java_org_preferanslab_NativeDecision_progressNative(JNIEnv*,jclass,jlong id){if(auto c=lookup(id))return static_cast<jlong>(c->progress());return 0;}
extern "C" JNIEXPORT jboolean JNICALL Java_org_preferanslab_NativeDecision_enterNative(JNIEnv*,jclass,jlong id){
    if(attached||decision_control)return JNI_FALSE;
    attached=lookup(id);if(!attached)return JNI_FALSE;
    decision_control=attached.get();return JNI_TRUE;
}
extern "C" JNIEXPORT void JNICALL Java_org_preferanslab_NativeDecision_leaveNative(JNIEnv*,jclass){
    if(attached){decision_control=nullptr;attached.reset();}
}
extern "C" JNIEXPORT void JNICALL Java_org_preferanslab_NativeDecision_releaseNative(JNIEnv*,jclass,jlong id){
    std::lock_guard<std::mutex> lock(registry_lock);registry.erase(id);
}
