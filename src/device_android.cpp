#include <jni.h>
#include <sched.h>
#include "Preferans.h"
extern "C" JNIEXPORT jint JNICALL Java_org_preferanslab_DeviceResources_affinityCount(JNIEnv*,jclass){
    cpu_set_t set;CPU_ZERO(&set);
    return sched_getaffinity(0,sizeof(set),&set)==0?CPU_COUNT(&set):-1;
}
extern "C" JNIEXPORT jlong JNICALL Java_org_preferanslab_DeviceResources_solverTableBytes(JNIEnv*,jclass){
    return static_cast<jlong>(Preferans::smallHashBytes());
}
