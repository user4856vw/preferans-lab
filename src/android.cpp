#include "benchmark.hpp"
#include "experiment.hpp"
#include "training.hpp"
#include <jni.h>
#include <bit>
#include <chrono>
#include <sstream>
#include <stdexcept>

namespace {
std::string experiment_string(JNIEnv* env, jstring input) {
    if (!input) throw std::invalid_argument("missing experiment selector");
    const char* bytes = env->GetStringUTFChars(input, nullptr);
    if (!bytes) throw std::runtime_error("experiment selector unavailable");
    std::string value(bytes);
    env->ReleaseStringUTFChars(input, bytes);
    return value;
}
void experiment_error(JNIEnv* env, const std::exception& error) {
    if (!env->ExceptionCheck()) if (auto cls = env->FindClass("java/lang/IllegalArgumentException"))
        env->ThrowNew(cls, error.what());
}
enum class ExperimentStop { Cancelled = 1, Deadline = 2 };

std::function<void()> batch_check(JNIEnv* env, jobject control, jlong limit_ms) {
    if (!control || limit_ms <= 0 || limit_ms > 30 * 60 * 1000)
        throw std::invalid_argument("invalid batch deadline or control");
    auto poll = env->GetMethodID(env->GetObjectClass(control), "poll", "()I");
    if (!poll) throw std::invalid_argument("invalid batch cancellation callback");
    using Clock = std::chrono::steady_clock;
    const auto deadline = Clock::now() + std::chrono::milliseconds(limit_ms);
    return [=] {
        auto state = env->CallIntMethod(control, poll);
        if (env->ExceptionCheck()) throw std::runtime_error("batch cancellation callback failed");
        switch (state) {
        case 0: break;
        case 1: throw pref::BatchStop{"paused"};
        case 2: throw pref::BatchStop{"stopped"};
        case 3: throw pref::BatchStop{"resource-stop"};
        default: throw std::invalid_argument("invalid batch cancellation status");
        }
        if (Clock::now() >= deadline) throw pref::BatchStop{"deadline"};
    };
}
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_AutomaticExperiment_executeDeal(JNIEnv* env, jclass,
    jint total, jint index, jint cards, jint budget, jlong seed, jlong analysis, jint trump, jboolean misere,
    jstring policy, jobject control, jlong limit_ms) {
    try {
        auto id = experiment_string(env, policy);
        pref::ExperimentConfig config{unsigned(total), unsigned(budget), unsigned(cards), std::uint64_t(seed),
            trump, bool(misere), pref::ExperimentSampling::Uniform, id, id, id, std::uint64_t(analysis)};
        auto result = pref::batch_deal(config, unsigned(index), batch_check(env, control, limit_ms));
        if (env->ExceptionCheck()) return nullptr;
        return env->NewStringUTF(result.c_str());
    } catch (const std::exception& error) { experiment_error(env, error); return nullptr; }
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_AutomaticExperiment_evaluateObservation(JNIEnv* env, jclass,
    jint actor, jint leader, jint declarer, jint trump, jboolean misere, jlong own, jlong unseen,
    jintArray remaining, jlongArray excluded, jintArray table, jint taken, jint budget, jlong analysis,
    jstring policy, jobject control, jlong limit_ms) {
    try {
        if (!remaining || !excluded || !table || env->GetArrayLength(remaining) != pref::seats ||
            env->GetArrayLength(excluded) != pref::seats || env->GetArrayLength(table) >= pref::seats ||
            own < 0 || own > UINT32_MAX || unseen < 0 || unseen > UINT32_MAX)
            throw std::invalid_argument("invalid batch public observation");
        std::array<jint, pref::seats> counts{}, cards{};
        std::array<jlong, pref::seats> masks{};
        const jsize length = env->GetArrayLength(table);
        env->GetIntArrayRegion(remaining, 0, pref::seats, counts.data());
        env->GetLongArrayRegion(excluded, 0, pref::seats, masks.data());
        env->GetIntArrayRegion(table, 0, length, cards.data());
        if (env->ExceptionCheck()) return nullptr;
        pref::InformationSet info{actor, leader, declarer, trump, bool(misere),
            pref::Mask(own), pref::Mask(unseen), {}, {}, std::vector<int>(cards.begin(), cards.begin() + length)};
        for (int seat = 0; seat < pref::seats; ++seat) {
            if (masks[seat] < 0 || masks[seat] > UINT32_MAX)
                throw std::invalid_argument("invalid batch public exclusion");
            info.remaining[seat] = counts[seat];
            info.forbidden[seat] = pref::Mask(masks[seat]);
        }
        auto id = experiment_string(env, policy);
        auto result = pref::batch_decision(info, taken, unsigned(budget), std::uint64_t(analysis),
            pref::experiment_policy(id), batch_check(env, control, limit_ms));
        return env->NewStringUTF(result.c_str());
    } catch (const pref::BatchStop&) { return nullptr; }
    catch (const std::exception& error) { experiment_error(env, error); return nullptr; }
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_PairedExperiment_registry(JNIEnv* env, jclass) {
    std::ostringstream json;
    json << '[';
    bool first = true;
    for (const auto& policy : pref::experiment_policies()) {
        if (!first) json << ',';
        json << "{\"id\":\"" << policy.id << "\",\"label\":\"" << policy.label
             << "\",\"description\":\"" << policy.description << "\",\"contracts\":[\"ordinary\",\"misere\"]}";
        first = false;
    }
    json << ']';
    return env->NewStringUTF(json.str().c_str());
}

namespace {
jint execute_experiment(JNIEnv* env,
    jint deals, jint budget, jint cards, jlong seed, jint trump, jboolean misere, jstring mode,
    jstring reference, jstring candidate, jstring opponents, jobject cancel, jlong limit_ms, jobject sink,
    std::optional<std::uint64_t> analysis_root, bool track_started) {
    try {
        if (deals < 1 || deals > 10000 || budget < 1 || budget > 10000 || cards < 1 || cards > 10 ||
            !sink || !cancel || limit_ms <= 0 || limit_ms > 30 * 60 * 1000)
            throw std::invalid_argument("invalid experiment workload or deadline");
        auto a = experiment_string(env, reference), b = experiment_string(env, candidate), against = experiment_string(env, opponents);
        pref::ExperimentConfig config{unsigned(deals), unsigned(budget), unsigned(cards), std::uint64_t(seed), trump,
            bool(misere), pref::experiment_sampling(experiment_string(env, mode)), a, b, against, analysis_root};
        auto accept = env->GetMethodID(env->GetObjectClass(sink), "accept", "(Ljava/lang/String;)V");
        auto stopped = env->GetMethodID(env->GetObjectClass(cancel), "get", "()Z");
        auto started = track_started ? env->GetMethodID(env->GetObjectClass(sink), "started", "(I)V") : nullptr;
        if (!accept || !stopped || (track_started && !started)) return -1;
        using Clock = std::chrono::steady_clock;
        const auto deadline = Clock::now() + std::chrono::milliseconds(limit_ms);
        const auto check = [&] {
            if (env->CallBooleanMethod(cancel, stopped)) throw ExperimentStop::Cancelled;
            if (Clock::now() >= deadline) throw ExperimentStop::Deadline;
        };
        check();
        auto tasks = pref::experiment_tasks(config, check);
        for (unsigned index = 0; index < tasks.size(); ++index) {
            check();
            if (started) {
                env->CallVoidMethod(sink, started, jint(index));
                if (env->ExceptionCheck()) return -1;
            }
            auto result = pref::experiment_deal(config, tasks[index], index, check);
            check();
            auto payload = env->NewStringUTF(result.c_str());
            if (!payload) return -1;
            env->CallVoidMethod(sink, accept, payload);
            env->DeleteLocalRef(payload);
            if (env->ExceptionCheck()) return -1;
        }
        return 0;
    } catch (ExperimentStop reason) { return static_cast<jint>(reason); }
    catch (const std::exception& error) { experiment_error(env, error); return -1; }
}
}

extern "C" JNIEXPORT jint JNICALL Java_org_preferanslab_PairedExperiment_execute(JNIEnv* env, jclass,
    jint deals, jint budget, jint cards, jlong seed, jint trump, jboolean misere, jstring mode,
    jstring reference, jstring candidate, jstring opponents, jobject cancel, jlong limit, jobject sink) {
    return execute_experiment(env,deals,budget,cards,seed,trump,misere,mode,reference,candidate,opponents,
        cancel,limit,sink,std::nullopt,false);
}

extern "C" JNIEXPORT jint JNICALL Java_org_preferanslab_PairedExperiment_executeTracked(JNIEnv* env, jclass,
    jint deals, jint budget, jint cards, jlong seed, jint trump, jboolean misere, jstring mode,
    jstring reference, jstring candidate, jstring opponents, jobject cancel, jlong limit, jobject sink,
    jboolean independent, jlong analysis_seed) {
    std::optional<std::uint64_t> root;
    if (independent) root=std::uint64_t(analysis_seed);
    return execute_experiment(env,deals,budget,cards,seed,trump,misere,mode,reference,candidate,opponents,
        cancel,limit,sink,root,true);
}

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
            else{auto x=pref::training_information(initial,history,viewer);auto estimates=pref::training_estimates(x,samples,decisionSeed,r.taken);recommended=pref::select_move(x,estimates,(x.misere&&viewer==x.declarer)?pref::DecisionPolicy::Zero:pref::DecisionPolicy::VoteThenMean,r.taken);for(auto m:estimates){if(!first)o<<',';first=false;o<<"{\"card\":"<<m.card<<",\"mean\":"<<m.mean<<",\"votes\":"<<m.votes<<",\"zero\":"<<m.zero<<'}';}}
        }
        o<<"],\"recommended\":"<<recommended<<",\"botCard\":";
        if((action==2&&!userTurn||action==3)&&!open&&!finished){
            auto legal=pref::legal(p);
            if(std::has_single_bit(legal))o<<std::countr_zero(legal);
            else o<<pref::training_bot(pref::training_information(initial,history,p.next()),samples,decisionSeed,r.taken,(p.misere&&p.next()==p.declarer)?pref::DecisionPolicy::Zero:pref::DecisionPolicy::VoteThenMean);
        }else o<<"null";
        o<<'}';return env->NewStringUTF(o.str().c_str());
    }catch(const std::exception& e){auto cls=env->FindClass("java/lang/IllegalArgumentException");if(cls)env->ThrowNew(cls,e.what());return nullptr;}
}
