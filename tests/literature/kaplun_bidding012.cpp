// AK-B-012, Kaplun p.185. Opening lead inference: post-discard models, not calibrated posterior.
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
const Mask own=hand({"S7","S8","S9","ST","C9","D9","HJ","HT","H9","H8"});
const Mask historical_dec=hand({"SA","CK","DA","DK","DT","D8","HA","HK","HQ","H7"});
const Mask historical_wh=hand({"SK","SQ","SJ","CA","CQ","CJ","CT","DQ","DJ","D7"});
const Mask historical_dead=hand({"C7","C8"}),unseen=~own;
const Mask clubs=Mask(255)<<24,diamonds=Mask(255)<<16,spades=Mask(255);
const Mask honors=hand({"CA","CK","CQ","CJ"});
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
Position make(Mask wh,Mask dead){Position p;p.hand={own,wh,unseen&~(wh|dead)};p.leader=0;p.declarer=2;p.trump=2;check(std::popcount(wh)==10&&std::popcount(dead)==2&&!(wh&dead)&&!((wh|dead)&own),"inventory");validate(p);return p;}
int score3(const c::Ledger& l,int co){return 10*((co==2?2:1)*(2*l.pool[0]-l.pool[1]-l.pool[2])+l.mountain[1]+l.mountain[2]-2*l.mountain[0])+3*(l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0]);}
int score(int t,int co){return score3(c::settlement(2,c::rank(7,2),2,{0,10-t,t},true,static_cast<c::Convention>(co)),co);}
std::vector<int> leads(){std::vector<int> a;for(Mask m=own;m;m&=m-1)a.push_back(std::countr_zero(m));return a;}
std::vector<int> values(Position p,bool cross){std::vector<int> v;for(int x:leads()){auto [q,g]=play(p,x);int t=g+optimized(q);if(cross)check(t==g+optimized_uncached(q),"lead differential");v.push_back(t);}return v;}
// Legal replay with trick counts, then a bounded witness for unprinted play.
struct State{Position p;std::array<int,3> n{};};
State step(State s,int x){check(legal(s.p)&bit(x),"source or branch legality");auto [q,g]=play(s.p,x);s.p=q;if(q.table.empty())++s.n[q.leader];return s;}
State prefix(State s,std::initializer_list<const char*> seq){for(auto x:seq)s=step(s,card(x));return s;}
int total(State s){int t=optimized(s.p);check(t==optimized_uncached(s.p),"branch solver differential");return s.n[2]+t;}
bool complete(State s,std::vector<int>& path,uint64_t& nodes){
 if(++nodes>200000)return false;constexpr std::array<int,3> goal{0,2,8};
 for(int j=0;j<3;++j)if(s.n[j]>goal[j])return false;
 if(!(s.p.hand[0]|s.p.hand[1]|s.p.hand[2]))return s.n==goal;
 for(Mask m=legal(s.p);m;m&=m-1){int x=std::countr_zero(m);path.push_back(x);if(complete(step(s,x),path,nodes))return true;path.pop_back();if(nodes>200000)break;}return false;
}
void historical(){
 auto p=make(historical_wh,historical_dead);check(p.hand[2]==historical_dec,"source inventory");
 auto a=c::Auction(0);a.say(-1);a.say(c::rank(6,0));a.say(c::rank(6,3));a.say(c::rank(6,3));a.say(c::rank(6,2));a.say(-1);
 check(a.finished&&a.owner==2&&a.contract_allowed(c::rank(7,2)),"source auction");
 auto v=values(p,true);auto cards=leads();for(size_t i=0;i<v.size();++i)std::cout<<"LEAD ["<<cards[i]<<","<<v[i]<<"]\n";
 State root{p};auto s=prefix(root,{"S7","SJ","SA","DA","D9","D7","DK","C9","DJ"});
 check(s.n==std::array<int,3>{0,0,3},"printed prefix");std::cout<<"PREFIX ";arr(s.n);std::cout<<"\n";
 std::vector<int> path;uint64_t nodes=0;check(complete(s,path,nodes),"historical completion witness");
 auto q=s;for(int x:path)q=step(q,x);check(q.n==std::array<int,3>{0,2,8},"source totals");std::cout<<"RESULT ";arr(q.n);std::cout<<"\nWITNESS ";arr(path);std::cout<<"\n";
 // Exhaust every second-seat response to C9, then every legal declarer
 // response. If the whister wins, examine all legal club returns, every
 // legal declarer ruff, and every legal first-seat reply.
 auto lead=step(root,card("C9"));
 for(Mask m=legal(lead.p);m;m&=m-1){int x=std::countr_zero(m);auto w=step(lead,x);
  for(Mask n=legal(w.p);n;n&=n-1){int y=std::countr_zero(n);auto z=step(w,y);
   std::cout<<"FIRST ["<<x<<","<<y<<","<<z.p.leader<<","<<total(z)<<"]\n";
   if(z.p.leader!=1)continue;
   for(Mask r=legal(z.p)&clubs;r;r&=r-1){int u=std::countr_zero(r);auto ret=step(z,u);
    for(Mask f=legal(ret.p);f;f&=f-1){int b=std::countr_zero(f);auto rr=step(ret,b);
     for(Mask e=legal(rr.p);e;e&=e-1){int h=std::countr_zero(e);auto end=step(rr,h);
      std::cout<<"RETURN ["<<x<<","<<y<<","<<u<<","<<b<<","<<h<<","<<end.p.leader<<","<<total(end)<<"]\n";
     }
    }
   }
  }
 }
 for(int co=0;co<3;++co)for(int t:{6,7,8})std::cout<<"FINANCE ["<<co<<","<<t<<","<<score(t,co)<<"]\n";
}
Mask draw(Mask pool,int n,std::mt19937_64& rng){std::vector<int> a;for(Mask m=pool;m;m&=m-1)a.push_back(std::countr_zero(m));Mask h=0;for(int j=0;j<n;++j){std::uniform_int_distribution<int> d(j,int(a.size())-1);std::swap(a[j],a[d(rng)]);h|=bit(a[j]);}return h;}
// All accepted worlds have equal probability under rejection sampling.
// Hypotheses about the unseen whister are deliberately explicit. The
// second hand's actual cards and actual dead cards are never input to sampling.
bool accepts(Mask wh,Mask dead,int model){
 if(!model)return true;
 Mask dec=unseen&~(wh|dead);
 if(std::popcount(dec&diamonds)<4||std::popcount(wh&clubs)<3||!(wh&honors))return false;
 if(model==2&&(std::popcount(wh&clubs)<4||std::popcount(wh&diamonds)<2||std::popcount(dec&clubs)>1))return false;
 return true;
}
void pilot(){
 auto cards=leads();std::cout<<"CARDS ";arr(cards);std::cout<<"\n";
 for(int model=0;model<3;++model){
  std::mt19937_64 rng(202612060185012ULL+model);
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
int main(){historical();pilot();std::cout<<"AK-B-012 VERIFIED\n";}
