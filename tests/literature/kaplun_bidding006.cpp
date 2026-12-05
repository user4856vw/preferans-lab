// AK-B-006 p.177: source reconstruction and fixed-deal tactical regression.
#include "competitive.hpp"
#include <array>
#include <bit>
#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
#include <iomanip>
using namespace pref;
namespace c=pref::competitive;
void check(bool x,const char* s){if(!x)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return 8*a+b;}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask first=hand({"SK","S9","S8","S7","CK","CT","D7","HQ","H9","H8"});
const Mask own=hand({"SA","SQ","SJ","CA","CQ","CJ","C8","DA","DK","HK"});
const Mask third=hand({"ST","C9","C7","DQ","DJ","DT","D9","D8","HA","HT"});
const Mask dead=hand({"HJ","H7"}),talon=hand({"DA","DK"}),unseen=~(own|dead);
Position make(Mask w){Position p;p.hand={w,own,unseen&~w};p.leader=0;p.declarer=1;p.trump=3;validate(p);return p;}
int score3(const c::Ledger& l,int co){
 return 10*((co==2?2:1)*(2*l.pool[1]-l.pool[0]-l.pool[2])+l.mountain[0]+l.mountain[2]-2*l.mountain[1])+3*(l.whists[1][0]+l.whists[1][2]-l.whists[0][1]-l.whists[2][1]);
}
int payoff(int level,int tricks,int a,int co,unsigned mask){
 auto l=c::settlement(1,c::rank(level,3),mask,{a,tricks,10-tricks-a},true,static_cast<c::Convention>(co));
 return score3(l,co);
}
int value(const Position& p){auto a=optimized(p),b=optimized_uncached(p);check(a==b,"cached/uncached mismatch");return a;}
std::pair<Position,int> prefix(Position p,std::initializer_list<const char*> cards){
 int won=0;for(auto s:cards){int x=card(s);check(legal(p)&bit(x),"source or witness illegal");auto [q,g]=play(p,x);p=q;won+=g;}return {p,won};
}
int main(){
 check(std::popcount(first)==10&&std::popcount(own)==10&&std::popcount(third)==10&&std::popcount(dead)==2,"inventory");
 check(!(first&own)&&!(first&third)&&!(own&third)&&~(first|own|third)==dead&&((own&talon)==talon),"inventory partition");
 check(std::popcount((own|dead)&~talon)==10,"prepickup inventory");
 auto p=make(first);check(p.hand[2]==third&&value(p)==7,"historical root");
 for(Mask m=legal(p);m;m&=m-1){int x=std::countr_zero(m);auto [q,g]=play(p,x);int t=g+value(q);
  int expected=x==card("SK")||x==card("CK")||x==card("CT")?8:7;check(t==expected,"opening regression");
  std::cout<<"LEAD ["<<x<<","<<t<<"]\n";}
 auto [rec,w]=prefix(p,{"S7","SA","ST","CA","C7","CT","CJ","C9","CK","SK","SJ","HT","H8","HK","HA","DQ","D7"});
 check(w==2&&value(rec)==5,"recorded concession");std::cout<<"RECORD ["<<w<<","<<value(rec)<<"]\n";
 auto [q,n]=prefix(p,{"H8","HK","HA","HT","H9","C8","SA","ST","S7"});
 check(n==2&&q.next()==1&&n+value(q)==7,"alternative prefix");
 for(Mask m=legal(q);m;m&=m-1){int x=std::countr_zero(m);auto [r,g]=play(q,x);int t=n+g+value(r);
  int expected=x==card("CA")||x==card("DA")||x==card("DK")?7:6;check(t==expected,"alternative continuation");
  std::cout<<"WITNESS ["<<x<<","<<t<<"]\n";}
 // Both whist: source 2/7/1 for successful outcome; counterfactual
 // 2/6/2 and 1/6/3 defensive splits kept separate.
 for(int co=0;co<3;++co)for(int lev:{6,7})for(int t:{6,7})for(int a:{1,2}){
  std::cout<<"SCORE ["<<co<<","<<lev<<","<<t<<","<<a<<","<<payoff(lev,t,a,co,5)<<"]\n";
 }
 // Independent conditional uniform post-pickup DD pilot. The real deal
 // is NOT injected as a sample; no inference from passes/whist or actual
 // hidden cards. Fixed discard and denomination, not an auction policy.
 constexpr unsigned N=256;std::mt19937_64 rng(202612050177006ULL);
 std::vector<int> cards;for(Mask m=unseen;m;m&=m-1)cards.push_back(std::countr_zero(m));
 for(unsigned i=0;i<N;++i){
  auto a=cards;Mask w=0;for(unsigned j=0;j<10;++j){std::uniform_int_distribution<unsigned> pick(j,19);std::swap(a[j],a[pick(rng)]);w|=bit(a[j]);}
  auto q=make(w);int t=optimized(q);if(i==0)check(t==optimized_uncached(q),"sample differential");
  std::cout<<"DRAW ["<<i<<","<<w<<","<<t;
  // Fixed one-whister scenario (first hand whists): aggregate declarer
  // utility determined by trick count, no actual defensive split needed.
  for(int co=0;co<3;++co)std::cout<<","<<payoff(7,t,10-t,co,1)-payoff(6,t,10-t,co,1);
  std::cout<<"]\n";
 }
 std::cout<<"AK-B-006 PASS\n";
}
