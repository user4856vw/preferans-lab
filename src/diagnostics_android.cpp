#include <jni.h>
#include "engine.hpp"
#include "Preferans.h"
#ifndef PREF_DIAG_REV
#define PREF_DIAG_REV "unknown"
#endif
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_EngineDiagnosticsActivity_nativeRevision(JNIEnv* env,jclass){
    return env->NewStringUTF(PREF_DIAG_REV);
}
extern "C" JNIEXPORT jlongArray JNICALL Java_org_preferanslab_EngineDiagnosticsActivity_nativeSnapshot(JNIEnv* env,jclass){
    pref::EngineDiagnostics d;
    if(!pref::try_engine_diagnostics(d))return nullptr;
    // Versioned fixed schema. No positions, cards, seeds or histories.
    jlong values[12]={1,static_cast<jlong>(d.root.solves),static_cast<jlong>(d.root.hits),
        static_cast<jlong>(Preferans::smallHashBytes())};
    for(int i=0;i<2;++i){
        auto& t=d.databases[i];int n=4+4*i;
        values[n]=t.loaded;values[n+1]=static_cast<jlong>(t.entries);
        values[n+2]=static_cast<jlong>(t.hits);values[n+3]=static_cast<jlong>(t.misses);
    }
    auto result=env->NewLongArray(12);
    if(result)env->SetLongArrayRegion(result,0,12,values);
    return result;
}
