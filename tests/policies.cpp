#include "misere_inference.hpp"
#include "table_game.hpp"
#include <set>
#include <iostream>
using namespace pref;
void check(bool b){if(!b)throw std::runtime_error("policy regression");}
int main(){
    InformationSet x;x.own=bit(0);x.unseen=bit(8)|bit(16)|bit(17)|bit(18);x.remaining={1,1,1};x.misere=true;
    PreparedSampler s(x);check(s.world_count()==12);std::set<std::array<Mask,3>> hands;
    for(unsigned i=0;i<s.world_count();++i)check(hands.insert(s.at(i).hand).second);
    x.forbidden[1]=~bit(8);PreparedSampler constrained(x);check(constrained.world_count()==3);
    for(unsigned i=0;i<3;++i)check(constrained.at(i).hand[1]==bit(8));
    bool bad=false;try{constrained.at(3);}catch(const std::invalid_argument&){bad=true;}check(bad);
    // Closed/open, partial trick, constraints and unique worlds.
    std::mt19937_64 rng(2026120109);
    for(int mode=0;mode<6;++mode)for(int size=1;size<=4;++size){
        auto p=training_deal(rng(),size,std::min(mode,no_trump),mode==5);auto q=p;std::vector<int> path;
        while(legal(q)){
            auto info=training_information(p,path,q.next());PreparedSampler sampler(info);
            // The hybrid fallback must reproduce every legacy estimator field
            // with the same seed, including integer multiplicities.
            for(unsigned budget:{1u,8u,32u,128u}){
                if(sampler.world_count()<=budget)continue;
                auto a=training_estimates(info,budget,42,0);
                auto b=world_estimates(info,budget,42,0,true);
                check(!b.exact&&b.worlds==budget&&a.size()==b.estimates.size());
                for(unsigned j=0;j<a.size();++j){
                    auto l=a[j],r=b.estimates[j];
                    check(l.card==r.card&&l.mean==r.mean&&l.votes==r.votes&&l.zero==r.zero&&l.histogram==r.histogram);
                }
            }
            if(sampler.world_count()<=128){
                auto a=world_estimates(info,128,42,0,true),b=world_estimates(info,128,99,0,true);
                check(a.exact&&a.worlds==sampler.world_count()&&a.estimates.size()==b.estimates.size());
                auto boundary=world_estimates(info,static_cast<unsigned>(sampler.world_count()),42,0,true);
                check(boundary.exact&&boundary.worlds==a.worlds);
                for(unsigned j=0;j<a.estimates.size();++j){auto r=a.estimates[j];check(r.histogram==b.estimates[j].histogram&&r.zero==b.estimates[j].zero&&r.votes==b.estimates[j].votes&&r.mean==b.estimates[j].mean&&r.histogram==boundary.estimates[j].histogram);
                    check(std::accumulate(r.histogram.begin(),r.histogram.end(),0u)==a.worlds);}
            }
            int c=std::countr_zero(legal(q));path.push_back(c);q=play(q,c).first;
        }
    }
    // A wins more often but costs more when it loses. Both scoring policies
    // prefer B for these exact counts; defender preference reverses.
    TrainingEstimate a{0,1.2,0,6},b{1,.5,0,5};
    a.histogram[0]=6;a.histogram[3]=4;b.histogram[0]=5;b.histogram[1]=5;
    x.observer=x.declarer=0;
    check(select_move(x,{a,b},DecisionPolicy::Zero,0)==0);
    check(select_move(x,{a,b},DecisionPolicy::ScoreSochi,0)==1);
    check(select_move(x,{a,b},DecisionPolicy::ScoreLeningrad,0)==1);
    x.observer=1;check(select_move(x,{a,b},DecisionPolicy::ScoreSochi,0)==0);
    TrainingEstimate c1{0,.4,0,18},c2{1,.3,0,15};
    c1.histogram[0]=18;c1.histogram[4]=2;c2.histogram[0]=15;c2.histogram[1]=4;c2.histogram[2]=1;
    x.observer=0;check(select_move(x,{c1,c2},DecisionPolicy::ScoreSochi,0)==0);
    check(select_move(x,{c1,c2},DecisionPolicy::ScoreLeningrad,0)==1);
    // Prior exactly uniform at pool 1; selected/discard likelihood positive
    // on actual generator output, unchanged by adding own cards from history.
    for(unsigned pool:{1,16,64})for(int i=0;i<20;++i){
        auto d=misere_selection::selected_deal(pool,i%3,(i/3)%3,rng);int g=misere_selection::rank_gaps(d.prebid,~d.prebid);
        check(selected_prior(g,pool)>0);if(pool==1)check(selected_prior(g,pool)==1);
        auto p=d.position;auto w=public_likelihood(p,p.leader,d.talon,{},pool,p.next(),false);check(w>0);
        std::vector<PublicPlay> history;int first=p.leader,who=p.next(),c=std::countr_zero(legal(p));history.push_back({who,c});p=play(p,c).first;
        check(public_likelihood(p,first,d.talon,history,pool,who,false)==w);
        check(public_likelihood(p,first,d.talon,history,pool,who,true)==w);
    }
    std::cout<<"exact support, score and inference fixtures passed\n";
}
