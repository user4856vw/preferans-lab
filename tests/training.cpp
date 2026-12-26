#include "training.hpp"
#include <algorithm>
#include <bit>
#include <iostream>
#include <stdexcept>
using namespace pref;
void check(bool b){if(!b)throw std::runtime_error("training regression");}
void live_vote_tie(){
    InformationSet x{};x.observer=x.declarer=0;x.misere=false;
    const std::vector<TrainingEstimate> a{{0,5.0,12,0},{1,7.0,12,0},{2,9.0,11,0}};
    check(select_move(x,a,DecisionPolicy::Vote,0)==0); // frozen experiment
    check(select_move(x,a,DecisionPolicy::VoteThenMean,0)==1);
    x.observer=1;
    check(select_move(x,a,DecisionPolicy::VoteThenMean,0)==0);
    x.misere=true;
    check(select_move(x,a,DecisionPolicy::VoteThenMean,0)==1); // defender maximizes declarer's tricks
}
int main(){
    live_vote_tie();
    for(int mode=0;mode<6;++mode){
        auto p=training_deal(42,4,std::min(mode,4),mode==5);
        auto p2=training_deal(42,4,std::min(mode,4),mode==5);
        check(p.hand==p2.hand);
        std::vector<int> path;auto root=replay(p,path);
        auto a=std::countr_zero(legal(root.position));auto b=std::countr_zero(legal(root.position)&~bit(a));
        auto branchA=replay(p,{a}),branchB=replay(p,{b});
        check(branchA.position.table[0]==a&&branchB.position.table[0]==b);
        check(replay(p,{}).position.hand==root.position.hand);
        auto q=p;int taken=0;
        while(legal(q)){int c=std::countr_zero(legal(q));path.push_back(c);auto [n,g]=play(q,c);q=n;taken+=g;}
        auto result=replay(p,path);check(result.taken==taken&&result.position.hand==q.hand&&path.size()==12);
        bool rejected=false;try{replay(p,{a,a});}catch(const std::invalid_argument&){rejected=true;}check(rejected);
        for(auto m:evaluate(p)){auto x=replay(p,{m.card});check(m.tricks==x.taken+exhaustive(x.position));}
        // Swap the concealed opponent hands. Same observable state, same sampled analysis.
        auto other=p;std::swap(other.hand[1],other.hand[2]);
        auto x=training_information(p,{},0),y=training_information(other,{},0);
        check(x.own==y.own&&x.unseen==y.unseen&&x.remaining==y.remaining&&x.forbidden==y.forbidden);
        auto u=training_estimates(x,16,123,0),v=training_estimates(y,16,123,0);
        check(u.size()==v.size());
        for(unsigned i=0;i<u.size();++i)check(u[i].card==v[i].card&&u[i].mean==v[i].mean&&u[i].votes==v[i].votes&&u[i].zero==v[i].zero);
        check(training_bot(x,16,123,0)==training_bot(y,16,123,0));
    }
    auto full=training_deal(42,10,no_trump,true);
    check(std::popcount(training_known_dead(full,0))==2&&training_known_dead(full,1)==0);
    auto a=std::countr_zero(legal(full));
    auto x=training_information(full,{a},1);
    check(std::popcount(x.unseen)==21); // 22 unknown before opening card; 21 after
    // A public show-out must constrain sampled opponent hands.
    Position small;small.hand={bit(0)|bit(8),bit(16)|bit(17),bit(1)|bit(9)};
    auto info=training_information(small,{0,16},2);
    check((info.forbidden[1]&Mask{255})==Mask{255});
    // Controlled selector examples: zero-success takes priority before failure;
    // after failure mean tricks takes priority, and defenders reverse the utility.
    InformationSet z;z.misere=true;z.declarer=0;z.observer=0;
    std::vector<TrainingEstimate> a2{{0,0.6,8,2},{1,0.8,4,5}};
    check(select_move(z,a2,DecisionPolicy::Zero,0)==1);
    check(select_move(z,a2,DecisionPolicy::Zero,1)==0);
    check(select_move(z,a2,DecisionPolicy::Vote,0)==0);
    z.observer=1;
    check(select_move(z,a2,DecisionPolicy::Zero,0)==0);
    check(select_move(z,a2,DecisionPolicy::Mean,0)==1);
    std::cout<<"Training replay and concealed-information tests passed\n";
}
