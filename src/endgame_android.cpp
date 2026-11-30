#include "packed_endgame.hpp"
#include <jni.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <sstream>
#include <stdexcept>
using namespace pref;
extern "C" JNIEXPORT void JNICALL Java_org_preferanslab_LabApplication_installEndgame(
    JNIEnv* env,jclass,jobject manager,jint depth){
    try{
        if(depth!=3&&depth!=4)throw std::invalid_argument("invalid depth");
        auto* mgr=AAssetManager_fromJava(env,manager);if(!mgr)throw std::runtime_error("asset manager unavailable");
        std::string name="endgame"+std::to_string(depth)+".bin";
        std::unique_ptr<AAsset,decltype(&AAsset_close)> asset(AAssetManager_open(mgr,name.c_str(),AASSET_MODE_STREAMING),AAsset_close);
        if(!asset)throw std::runtime_error("missing "+name);
        auto n=AAsset_getLength64(asset.get());if(n<=0||n>32*1024*1024)throw std::runtime_error("invalid asset length");
        std::string bytes(static_cast<std::size_t>(n),'\0');
        std::size_t pos=0;while(pos<bytes.size()){
            int r=AAsset_read(asset.get(),bytes.data()+pos,bytes.size()-pos);if(r<=0)throw std::runtime_error("truncated asset");pos+=r;}
        std::istringstream in(bytes,std::ios::binary);
        auto db=std::make_shared<PackedEndgame>(in);
        if(db->depth()!=depth)throw std::runtime_error("wrong asset depth");
        install_packed_endgame(db);
    }catch(const std::exception& e){auto cls=env->FindClass("java/lang/IllegalStateException");if(cls)env->ThrowNew(cls,e.what());}
}
