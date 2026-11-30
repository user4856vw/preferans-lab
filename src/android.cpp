#include "benchmark.hpp"
#include <jni.h>
#include <stdexcept>
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_MainActivity_runBenchmark(JNIEnv* env,jclass,jint deals,jint samples,jint cards,jlong seed,jint trump,jboolean misere){
    try{if(deals<=0||samples<=0||cards<=0)throw std::invalid_argument("positive counts required");auto s=pref::benchmark(deals,samples,cards,static_cast<std::uint64_t>(seed),trump,misere);return env->NewStringUTF(s.c_str());}catch(const std::exception& e){auto cls=env->FindClass("java/lang/IllegalArgumentException");if(cls)env->ThrowNew(cls,e.what());return nullptr;}
}
