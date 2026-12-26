#include "training_position.hpp"
#include "training.hpp"
#include <jni.h>
#include <chrono>
#include <cmath>
#include <locale>
#include <sstream>

namespace {
using namespace pref;

template<typename T>
void json_array(std::ostream& out,const T& a){
    out<<'[';
    bool first=true;
    for(auto val:a){if(!first)out<<',';first=false;out<<val;}
    out<<']';
}
std::vector<int> integers(JNIEnv* env,jintArray input,int max){
    if(!input||env->GetArrayLength(input)>max)throw std::invalid_argument("invalid training array");
    std::vector<jint> values(env->GetArrayLength(input));
    if(!values.empty())env->GetIntArrayRegion(input,0,values.size(),values.data());
    return {values.begin(),values.end()};
}
Mask mask(jlong value){
    if(value<0||std::uint64_t(value)>~Mask{0})throw std::invalid_argument("invalid training mask");
    return Mask(value);
}
jstring fail(JNIEnv* env,const std::exception& e){
    if(auto cls=env->FindClass("java/lang/IllegalArgumentException"))env->ThrowNew(cls,e.what());
    return nullptr;
}

std::vector<TrainingEstimate> exact_estimates(const Position& p,int taken,const std::function<void()>& check){
    std::vector<TrainingEstimate> out;
    bool maximize=(p.next()==p.declarer)!=p.misere;
    double best=maximize?-1:11;
    for(Mask cards=legal(p);cards;cards&=cards-1){
        check();
        int card=std::countr_zero(cards);
        auto [after,extra]=play(p,card);
        double total=taken+extra+optimized(after);
        out.push_back({card,total,0,unsigned(total==0)});
        best=maximize?std::max(best,total):std::min(best,total);
    }
    for(auto& estimate:out)estimate.votes=estimate.mean==best;
    return out;
}
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TrainingScenario_randomHands(JNIEnv* env,jclass,
    jlong seed,jint cards,jint mode,jint first,jint declarer,jint profile,jint level){
    try{
        auto root=pref::random_training_position(seed,cards,mode,first,declarer,profile,level);
        pref::training_frame(root,{});
        std::ostringstream out;
        out<<"{\"hands\":";json_array(out,root.position.hand);
        out<<",\"out\":"<<root.public_out<<",\"discard\":"<<root.discard<<",\"talon\":";
        json_array(out,root.talon);out<<'}';
        return env->NewStringUTF(out.str().c_str());
    }catch(const std::exception& e){return fail(env,e);}
}

extern "C" JNIEXPORT jstring JNICALL Java_org_preferanslab_TrainingScenario_view(JNIEnv* env,jclass,
    jlongArray masks,jintArray config,jintArray tricks,jintArray table,jintArray prefix,jintArray talon,jintArray line,
    jlong analysis,jint viewer,jboolean open,jint samples,jint action,jobject cancellation,jboolean unknown_discard){
    try{
        if(!masks||env->GetArrayLength(masks)!=9||viewer<0||viewer>=3||samples<1||samples>128||action<0||action>3)
            throw std::invalid_argument("invalid training request");
        auto cfg=integers(env,config,6);
        auto totals=integers(env,tricks,3);
        if(cfg.size()!=6||totals.size()!=3)throw std::invalid_argument("invalid training metadata");
        std::array<jlong,9> raw{};
        env->GetLongArrayRegion(masks,0,raw.size(),raw.data());
        TrainingPosition root;
        root.unknown_synthetic_discard=unknown_discard;
        for(int i=0;i<3;++i){
            root.position.hand[i]=mask(raw[i]);root.voids[i]=mask(raw[i+6]);root.tricks[i]=totals[i];
        }
        root.played=mask(raw[3]);root.public_out=mask(raw[4]);root.discard=mask(raw[5]);
        root.first=cfg[0];root.position.leader=cfg[1];root.position.declarer=cfg[2];
        root.mode=cfg[3];root.convention=cfg[4]/16;root.level=cfg[4]%16;root.whist_mask=cfg[5];
        root.position.trump=root.mode<0?no_trump:std::min(root.mode,no_trump);root.position.misere=root.mode==5;
        root.position.table=integers(env,table,2);root.recorded_prefix=integers(env,prefix,30);root.talon=integers(env,talon,2);
        auto continuation=integers(env,line,30);
        auto frame=training_frame(root,continuation);
        const auto& p=frame.position;
        int actor=p.next();
        auto relative=[viewer](int seat){return seat<0?-1:(seat-viewer+3)%3;};
        Mask legal=training_legal(root,frame);
        bool show_moves=open||actor==viewer;
        bool estimates_visible=action==1||action==3;
        int recommendation=-1;
        WorldEstimate estimate;
        std::vector<std::pair<int,int>> raspas_scores;
        auto convention=static_cast<competitive::Convention>(root.convention);
        int completed=frame.tricks[0]+frame.tricks[1]+frame.tricks[2];
        int talon_card=root.mode==-1&&!competitive::rostov(convention)&&completed<2?root.talon[completed]:-1;
        if(action&&legal&&(!estimates_visible||show_moves)){
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(20);
            jmethodID getter=cancellation?env->GetMethodID(env->GetObjectClass(cancellation),"get","()Z"):nullptr;
            const auto check=[&]{
                if(getter&&env->CallBooleanMethod(cancellation,getter))throw std::runtime_error("training analysis cancelled");
                if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("training analysis exceeded 20 seconds");
            };
            check();
            if(root.mode==-1){
                int led=talon_card>=0?talon_card/ranks:p.table.empty()?-1:p.table.front()/ranks;
                competitive::RaspasView public_view{p.hand[actor],led,p.table};
                recommendation=competitive::raspas_bot(public_view);
                if(estimates_visible){
                    int winner=competitive::raspas_leading_card(public_view);
                    for(Mask cards=legal;cards;cards&=cards-1){
                        int card=std::countr_zero(cards);
                        raspas_scores.emplace_back(card,competitive::raspas_move_score(card,led,winner));
                    }
                }
            }else if(std::has_single_bit(legal)&&!estimates_visible){
                recommendation=std::countr_zero(legal);
            }else{
                int taken=frame.tricks[p.declarer];
                auto info=training_projection(root,frame);
                auto policy=p.misere&&actor==p.declarer?DecisionPolicy::Zero:DecisionPolicy::VoteThenMean;
                if(open&&action!=3){
                    estimate={exact_estimates(p,taken,check),1,true};
                }else{
                    // Match the inherited independent stream for an identical position and seed.
                    std::mt19937_64 rng(static_cast<std::uint64_t>(analysis));
                    for(std::size_t i=0;i<continuation.size()+root.recorded_prefix.size()+root.position.table.size();++i)rng();
                    estimate={training_estimates(info,samples,rng(),taken,check),unsigned(samples),false};
                }
                recommendation=select_move(info,estimate.estimates,policy,taken);
            }
            check();
        }
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out.precision(17);
        out<<"{\"phase\":2,\"next\":"<<relative(actor)<<",\"leader\":"<<relative(p.leader)
           <<",\"declarer\":"<<(root.mode==-1?-1:relative(p.declarer))
           <<",\"legal\":"<<(show_moves?legal:0)<<",\"done\":"<<(legal?"false":"true")
           <<",\"forced\":"<<(show_moves&&std::has_single_bit(legal)?"true":"false")
           <<",\"own\":"<<p.hand[viewer]<<",\"knownOut\":"<<training_visible_out(root,frame,viewer)
           <<",\"hands\":[";
        std::array<int,3> remaining{},rotated_tricks{};
        for(int i=0;i<3;++i){
            int seat=(i+viewer)%3;
            if(i)out<<',';
            if(i==0||open)out<<p.hand[seat];else out<<"null";
            remaining[i]=std::popcount(p.hand[seat]);rotated_tricks[i]=frame.tricks[seat];
        }
        out<<"],\"remaining\":";json_array(out,remaining);
        out<<",\"tricks\":";json_array(out,rotated_tricks);
        if(root.whist_mask>=0){
            unsigned rotated_whists=0;
            for(int i=0;i<3;++i)if(root.whist_mask&(1<<i))rotated_whists|=1u<<relative(i);
            out<<",\"whistMask\":"<<rotated_whists;
            if(!legal&&completed==10&&root.mode>=0){
                auto ledger=competitive::settlement(relative(p.declarer),competitive::rank(root.level,root.mode),
                    rotated_whists,rotated_tricks,true,convention);
                out<<",\"trainingScore\":{\"pool\":";json_array(out,ledger.pool);
                out<<",\"mountain\":";json_array(out,ledger.mountain);
                out<<",\"whists\":[";
                for(int i=0;i<3;++i){if(i)out<<',';json_array(out,ledger.whists[i]);}
                out<<"]}";
            }
        }
        out<<",\"trickNumber\":"<<completed+1;
        out<<",\"table\":";json_array(out,p.table);
        out<<",\"last\":";json_array(out,frame.last);
        out<<",\"lastLeader\":"<<relative(frame.last_leader)<<",\"lastWinner\":"<<relative(frame.last_winner)
           <<",\"talonCard\":"<<talon_card<<",\"recommendation\":"<<recommendation
           <<",\"analysisCount\":"<<estimate.worlds<<",\"analysisExact\":"<<(estimate.exact?"true":"false")
           <<",\"analysis\":[";
        if(estimates_visible)for(std::size_t i=0;i<estimate.estimates.size();++i){
            if(i)out<<',';
            const auto& row=estimate.estimates[i];
            out<<"{\"card\":"<<row.card<<",\"mean\":"<<row.mean<<",\"votes\":"<<row.votes<<",\"zero\":"<<row.zero;
            if(!estimate.exact&&estimate.worlds>1){
                double squared=0;
                for(std::size_t t=0;t<row.histogram.size();++t){
                    double delta=double(t)-row.mean;
                    squared+=row.histogram[t]*delta*delta;
                }
                out<<",\"samplingError\":"<<std::sqrt(squared/(double(estimate.worlds)*(estimate.worlds-1)));
            }
            out<<'}';
        }
        for(std::size_t i=0;i<raspas_scores.size();++i){
            if(i)out<<',';
            out<<"{\"card\":"<<raspas_scores[i].first<<",\"heuristic\":"<<raspas_scores[i].second<<'}';
        }
        out<<"]}";
        return env->NewStringUTF(out.str().c_str());
    }catch(const std::exception& e){return fail(env,e);}
}
