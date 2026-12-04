// Reuse frozen AK-B-002 information boundary, scoring and fixtures, unchanged.
#define main kaplun_bidding002_original_main
#include "kaplun_bidding002.cpp"
#undef main
#include <chrono>
#include <tuple>
#include <set>
enum Policy {SampleMean,ExactMean,ExactSet,ExactUtility,PolicyCount};
const char* names[]={"sample24_mean","exact_mean","exact_set","exact_utility"};
struct Choice{int card=-1;unsigned worlds=0;bool exact=false;};
Choice decide(const InformationSet& x,int taken,uint64_t seed,Policy policy){
    // In open 7C defence the only private uncertainty is the two discards.
    // The declarer knows his own discards and both visible defending hands.
    auto z=world_estimates(x,policy==SampleMean?24:66,seed,taken,true);
    check(z.worlds>0&&z.worlds<=66,"open support exceeds 66");
    check(policy==SampleMean||z.exact,"exact policy unexpectedly sampled");
    if(x.observer==2||policy==SampleMean||policy==ExactMean)
        return {select_move(x,z.estimates,DecisionPolicy::Mean,taken),z.worlds,z.exact};
    // Integer lexicographic objectives; no epsilon and no fitted threshold.
    auto key=[&](const TrainingEstimate& a){
        int made=0,tricks=0,utility=0;
        for(int t=0;t<=10;++t){int n=a.histogram[t];made+=(t>=7)*n;tricks+=t*n;
            // Under fixed single whister, combined defender score does not
            // depend on the split of their tricks. Four-player doubled model.
            auto s=score({10-t,0,t},true,2,true);utility+=(s[0]+s[1])*n;}
        return policy==ExactSet?std::tuple{made,tricks,a.card}:std::tuple{-utility,tricks,a.card};
    };
    auto best=std::min_element(z.estimates.begin(),z.estimates.end(),[&](auto& a,auto& b){return key(a)<key(b);});
    check(best!=z.estimates.end(),"no moves");return {best->card,z.worlds,z.exact};
}
struct Measured{Result result;uint64_t worlds=0,decisions=0,exact=0,us=0;};
Measured run_game(Position p,Mask d,Mask talon,uint64_t seed,Policy policy,int forced=-1){
    Public pub;Measured out;auto& r=out.result;std::mt19937_64 rng(seed);
    for(int k=0;k<30;++k){
        int who=p.next();Mask m=legal(p);check(m!=0,"empty legal");auto s=rng();int move;
        if(k==0&&forced>=0)move=forced;
        else if(std::has_single_bit(m))move=std::countr_zero(m);
        else{auto x=actor_view(pub,p,talon,d,true);
            auto begin=std::chrono::steady_clock::now();auto choice=decide(x,r.tricks[2],s,policy);
            out.us+=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-begin).count();
            move=choice.card;out.worlds+=choice.worlds;++out.decisions;out.exact+=choice.exact;
        }
        check(m&bit(move),"illegal choice");if(k==0)r.lead=move;r.path.push_back(move);
        if(!pub.table.empty()&&move/8!=pub.table[0]/8){pub.forbidden[who]|=Mask{255}<<(8*(pub.table[0]/8));if(move/8!=3)pub.forbidden[who]|=Mask{255}<<24;}
        auto q=play(p,move).first;if(pub.table.size()==2)++r.tricks[q.leader];
        pub.available&=~bit(move);--pub.remaining[who];pub.leader=q.leader;pub.table=q.table;p=q;
    }
    check(r.tricks[0]+r.tricks[1]+r.tricks[2]==10,"trick sum");return out;
}
void root_audit(Position p,Mask d,Mask t){
    Public pub;auto x=actor_view(pub,p,t,d,true);PreparedSampler sampler(x);check(sampler.world_count()==66,"root support");
    auto z=world_estimates(x,66,1,0,true);check(z.exact&&z.worlds==66,"root enumeration");
    std::array<int,11> oracle{};
    for(uint64_t j=0;j<sampler.world_count();++j){auto w=sampler.at(j);auto moves=evaluate(w);int v=11;for(auto m:moves)v=std::min(v,m.tricks);++oracle[v];}
    std::cout<<"ROOT_ORACLE ";arr(oracle);std::cout<<std::endl;
    for(auto m:z.estimates){std::cout<<"ROOT {\"card\":"<<m.card<<",\"histogram\":";arr(m.histogram);std::cout<<"}"<<std::endl;}
    std::cout<<"EXACT_CHOICES [";for(int k=1;k<PolicyCount;++k){if(k>1)std::cout<<",";std::cout<<decide(x,0,1,Policy(k)).card;}std::cout<<"]"<<std::endl;
    // All compatible talons and hidden discard partitions yield identical
    // opening information (the talon cannot be in either exposed hand).
    for(Mask talon:pairs(p.hand[2]|d)){
        auto y=actor_view(pub,p,talon,d,true);auto a=world_estimates(y,66,2,0,true);
        check(a.estimates.size()==z.estimates.size(),"talon moves");
        for(size_t j=0;j<a.estimates.size();++j)check(a.estimates[j].card==z.estimates[j].card&&a.estimates[j].histogram==z.estimates[j].histogram,"irrelevant talon changed support");
    }
    for(Mask hidden:pairs(p.hand[2]|d)){auto w=position(p.hand[0],hidden);auto y=actor_view(pub,w,t,hidden,true);check(equal(x,y),"hidden partition leak");}
}
void report(int cohort,int id,Position p,Mask d,Mask t,uint64_t seed){
    boundary(p,t,d);
    std::cout<<"CASE {\"cohort\":"<<cohort<<",\"id\":"<<id<<",\"first\":"<<p.hand[0]<<",\"second\":"<<p.hand[1]<<",\"third\":"<<p.hand[2]<<",\"dead\":"<<d<<",\"talon\":"<<t<<",\"seed\":"<<seed<<",\"dd\":"<<optimized(p)<<",\"variants\":[";
    for(int k=0;k<PolicyCount+(cohort==0?1:0);++k){
        auto r=run_game(p,d,t,seed,k<PolicyCount?Policy(k):ExactSet,k==PolicyCount?card("S7"):-1);
        if(k)std::cout<<",";
        std::cout<<"{\"policy\":\""<<(k<PolicyCount?names[k]:"forced_S7_diagnostic")<<"\",\"lead\":"<<r.result.lead<<",\"tricks\":";arr(r.result.tricks);
        std::cout<<",\"path\":";arr(r.result.path);std::cout<<",\"worlds\":"<<r.worlds<<",\"decisions\":"<<r.decisions<<",\"exact\":"<<r.exact<<",\"us\":"<<r.us<<",\"scores\":[";
        for(int c=0;c<4;++c){if(c)std::cout<<",";arr(score(r.result.tricks,true,std::min(c,2),c==3));}std::cout<<"]}";
    }std::cout<<"]}"<<std::endl;
}
int main(){
    auto p=position(first,dead);root_audit(p,dead,hand({"DJ","D9"}));
    std::mt19937_64 rng(202612040303ULL);
    // Historical distribution: talon variants are not independent deals.
    int id=0;for(auto t:pairs(third|dead))report(0,id++,p,dead,t,rng());
    // Entire 66-partition population, both defending hands fixed.
    id=0;for(auto d:pairs(~(first|second))){auto w=position(first,d);auto t=choose_pair(w.hand[2]|d,rng);report(1,id++,w,d,t,rng());}
    // Fresh independently seeded synthetic cohorts, no tuning on their outcomes.
    for(int co=2;co<=3;++co){
        std::vector<int> cards;for(int i=0;i<32;++i)if(co==3||!(second&bit(i)))cards.push_back(i);
        int n=0,attempt=0;std::set<std::array<Mask,3>> seen;
        while(n<96){check(++attempt<100000,"rejection limit");std::shuffle(cards.begin(),cards.end(),rng);
            Position w;Mask d=0;
            if(co==2){Mask f=0;for(int j=0;j<10;++j)f|=bit(cards[j]);d=bit(cards[10])|bit(cards[11]);w=position(f,d);}
            else{w.leader=0;w.declarer=2;w.trump=3;for(int j=0;j<30;++j)w.hand[j/10]|=bit(cards[j]);d=bit(cards[30])|bit(cards[31]);validate(w);}
            if(std::popcount(w.hand[2]&(Mask(255)<<24))<3||c::strength(w.hand[2],3)<23||!seen.insert(w.hand).second)continue;
            auto t=choose_pair(w.hand[2]|d,rng);report(co,n++,w,d,t,rng());
        }
        std::cerr<<"COHORT "<<co<<" attempts "<<attempt<<std::endl;
    }
}
