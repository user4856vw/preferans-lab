// AK-B-010, Kaplun p.183. Opening lead inference: post-discard models, not calibrated posterior.
#include "competitive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
#include <numeric>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(8*a+b);}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask own=hand({"SK","CJ","CT","C9","C8","DJ","HA","HQ","HT","H8"});
const Mask historical_dec=hand({"SA","CA","CK","CQ","C7","DK","DQ","D9","D8","D7"});
const Mask historical_wh=hand({"SQ","SJ","S8","S7","DA","DT","HK","HJ","H9","H7"});
const Mask historical_dead=hand({"ST","S9"}),unseen=~own;
const Mask clubs=Mask(255)<<24,diamonds=Mask(255)<<16,spades=Mask(255);
const Mask honors=hand({"DA","DK"});
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
Position make(Mask wh,Mask dead){Position p;p.hand={own,unseen&~(wh|dead),wh};p.leader=0;p.declarer=1;p.trump=2;check(std::popcount(wh)==10&&std::popcount(dead)==2&&!(wh&dead)&&!((wh|dead)&own),"inventory");validate(p);return p;}
int score3(const c::Ledger& l,int co){return 10*((co==2?2:1)*(2*l.pool[0]-l.pool[1]-l.pool[2])+l.mountain[1]+l.mountain[2]-2*l.mountain[0])+3*(l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0]);}
int score(int t,int co){return score3(c::settlement(1,c::rank(8,2),4,{0,t,10-t},true,static_cast<c::Convention>(co)),co);}
std::vector<int> leads(){std::vector<int> a;for(Mask m=own;m;m&=m-1)a.push_back(std::countr_zero(m));return a;}
std::vector<int> values(Position p,bool cross){std::vector<int> v;for(int x:leads()){auto [q,g]=play(p,x);int t=g+optimized(q);if(cross)check(t==g+optimized_uncached(q),"lead differential");v.push_back(t);}return v;}
void historical(){
 auto p=make(historical_wh,historical_dead);check(p.hand[1]==historical_dec,"source inventory");
 auto a=c::Auction(0,c::rank(7,0));a.say(-1);a.say(c::rank(7,0));a.say(-1);check(a.finished&&a.owner==1&&a.contract_allowed(c::rank(8,2)),"source auction");
 auto v=values(p,true);auto cards=leads();for(size_t i=0;i<v.size();++i)std::cout<<"LEAD ["<<cards[i]<<","<<v[i]<<"]\n";
 std::array<int,3> n{};int k=0;
 // First five source tricks in chronological order; remaining five are
 // an explicit legal completion consistent with printed totals.
 for(auto s:{"SK","SA","S7","DQ","DA","DJ","SQ","H8","D7","DK","DT","HT","D9","H7","HQ","D8","H9","HA","CA","HK","C8","CK","HJ","C9","CQ","S8","CT","C7","SJ","CJ"}){
  int x=card(s);check(legal(p)&bit(x),"source/witness legal");auto [q,g]=play(p,x);p=q;if(p.table.empty())++n[p.leader];if(++k==15){check(n==std::array<int,3>{0,4,1},"printed prefix");std::cout<<"PREFIX ";arr(n);std::cout<<"\n";}
 }
 check(n==std::array<int,3>{1,8,1},"source outcome");std::cout<<"RESULT ";arr(n);std::cout<<"\n";
 for(int co=0;co<3;++co)std::cout<<"FINANCE ["<<co<<","<<score(8,co)<<","<<score(7,co)<<","<<score(7,co)-score(8,co)<<"]\n";
 check(score(8,2)==-120&&score(7,2)==210,"source finance Leningrad");
}
Mask draw(Mask pool,int n,std::mt19937_64& rng){std::vector<int> a;for(Mask m=pool;m;m&=m-1)a.push_back(std::countr_zero(m));Mask h=0;for(int j=0;j<n;++j){std::uniform_int_distribution<int> d(j,int(a.size())-1);std::swap(a[j],a[d(rng)]);h|=bit(a[j]);}return h;}
// All accepted worlds have equal probability under rejection sampling.
// Hypotheses about the unseen whister are deliberately explicit. The
// third hand's actual cards and actual dead cards are never input to sampling.
bool accepts(Mask wh,Mask dead,int model){
 if(!model)return true;
 Mask dec=unseen&~(wh|dead);
 if(std::popcount(dec&diamonds)<4||std::max(std::popcount(dec&clubs),std::popcount(dec&spades))<3)return false;
 if(std::popcount(wh&diamonds)<2||!(wh&honors))return false;
 if(model==2&&bool(wh&clubs))return false;
 return true;
}
void pilot(){
 auto cards=leads();std::cout<<"CARDS ";arr(cards);std::cout<<"\n";
 for(int model=0;model<3;++model){
  std::mt19937_64 rng(202612050183010ULL+model);
  unsigned rejects=0;
  // 32 independent training worlds, 128 independent holdout; choice of
  // best lead fixed from the training set for each hypothesis.
  std::vector<int> train(cards.size(),0);
  for(unsigned i=0;i<160;++i){
   Mask wh=0,dead=0;do{wh=draw(unseen,10,rng);dead=draw(unseen&~wh,2,rng);++rejects;check(rejects<2000000,"bounded model sampler");}while(!accepts(wh,dead,model));
   auto v=values(make(wh,dead),i==0);
   if(i<32){for(size_t j=0;j<v.size();++j)train[j]+=score(v[j],2);}
   else{std::cout<<"DRAW {\"model\":"<<model<<",\"i\":"<<i-32<<",\"wh\":"<<wh<<",\"dead\":"<<dead<<",\"tricks\":";arr(v);std::cout<<"}\n";}
  }
  size_t best=std::distance(train.begin(),std::max_element(train.begin(),train.end()));
  size_t bestclub=cards.size();for(size_t j=0;j<cards.size();++j)if(cards[j]/8==3&&(bestclub==cards.size()||train[j]>train[bestclub]))bestclub=j;
  check(bestclub<cards.size(),"club candidate");std::cout<<"PLAN {\"model\":"<<model<<",\"best\":"<<best<<",\"club\":"<<bestclub<<",\"attempts\":"<<rejects<<",\"train_score3\":";arr(train);std::cout<<"}\n";
 }
}
int main(){historical();pilot();std::cout<<"AK-B-010 VERIFIED\n";}
