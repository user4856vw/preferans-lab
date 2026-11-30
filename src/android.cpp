#include "benchmark.hpp"
#include "training.hpp"
#include <jni.h>
#include <bit>
#include <sstream>
#include <stdexcept>
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_MainActivity_runBenchmark(JNIEnv* env,jclass,jint deals,jint samples,jint cards,jlong seed,jint trump,jboolean misere){
    try{if(deals<=0||samples<=0||cards<=0)throw std::invalid_argument("positive counts required");auto s=pref::benchmark(deals,samples,cards,static_cast<std::uint64_t>(seed),trump,misere);return env->NewStringUTF(s.c_str());}catch(const std::exception& e){auto cls=env->FindClass("java/lang/IllegalArgumentException");if(cls)env->ThrowNew(cls,e.what());return nullptr;}
}
extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TrainingActivity_position(JNIEnv* env,jclass,jlong seed,jlong analysisSeed,jint cards,jint trump,jboolean misere,jint viewer,jboolean open,jintArray path,jint samples,jint action){
    try{
        if(!path||viewer<0||viewer>=pref::seats||samples<=0||samples>10000||action<0||action>3||env->GetArrayLength(path)>30)throw std::invalid_argument("invalid training request");
        auto initial=pref::training_deal(static_cast<std::uint64_t>(seed),cards,trump,misere);
        std::vector<jint> raw(env->GetArrayLength(path));if(!raw.empty())env->GetIntArrayRegion(path,0,raw.size(),raw.data());
        std::vector<int> history(raw.begin(),raw.end());auto r=pref::replay(initial,history);const auto& p=r.position;
        bool finished=!(p.hand[0]|p.hand[1]|p.hand[2]);bool userTurn=open||p.next()==viewer;
        // Independent random stream for the inference engine, never the deal seed.
        std::mt19937_64 rng(static_cast<std::uint64_t>(analysisSeed));
        for(auto c:history){(void)c;rng();}
        auto decisionSeed=rng();
        std::ostringstream o;o<<"{\"hands\":[";
        for(int i=0;i<3;++i){if(i)o<<',';if(open||i==viewer)o<<p.hand[i];else o<<"null";}
        o<<"],\"remaining\":["<<std::popcount(p.hand[0])<<','<<std::popcount(p.hand[1])<<','<<std::popcount(p.hand[2])<<"],\"next\":"<<p.next()<<",\"leader\":"<<p.leader<<",\"taken\":"<<r.taken<<",\"legal\":"<<(userTurn?pref::legal(p):0)<<",\"knownDead\":"<<pref::training_known_dead(initial,viewer)<<",\"finished\":"<<(finished?"true":"false")<<",\"table\":[";
        for(unsigned i=0;i<p.table.size();++i){if(i)o<<',';o<<p.table[i];}
        int recommended=-1;
        o<<"],\"analysis\":[";
        if(action==1&&!finished&&userTurn){
            bool first=true;
            if(open){for(auto m:pref::evaluate(p)){if(!first)o<<',';first=false;o<<"{\"card\":"<<m.card<<",\"mean\":"<<r.taken+m.tricks<<'}';}}
            else{auto x=pref::training_information(initial,history,viewer);auto estimates=pref::training_estimates(x,samples,decisionSeed,r.taken);recommended=pref::select_move(x,estimates,(x.misere&&viewer==x.declarer)?pref::DecisionPolicy::Zero:pref::DecisionPolicy::Vote,r.taken);for(auto m:estimates){if(!first)o<<',';first=false;o<<"{\"card\":"<<m.card<<",\"mean\":"<<m.mean<<",\"votes\":"<<m.votes<<",\"zero\":"<<m.zero<<'}';}}
        }
        o<<"],\"recommended\":"<<recommended<<",\"botCard\":";
        if((action==2&&!userTurn||action==3)&&!open&&!finished){
            auto legal=pref::legal(p);
            if(std::has_single_bit(legal))o<<std::countr_zero(legal);
            else o<<pref::training_bot(pref::training_information(initial,history,p.next()),samples,decisionSeed,r.taken,(p.misere&&p.next()==p.declarer)?pref::DecisionPolicy::Zero:pref::DecisionPolicy::Vote);
        }else o<<"null";
        o<<'}';return env->NewStringUTF(o.str().c_str());
    }catch(const std::exception& e){auto cls=env->FindClass("java/lang/IllegalArgumentException");if(cls)env->ThrowNew(cls,e.what());return nullptr;}
}
