// AK-B-005, Kaplun pp.175-176. Research-only whist protocol and settlement.
#include "competitive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(8*a+b);}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask first=hand({"SK","CQ","CT","C9","C8","C7","DA","DQ","D9","D8"});
const Mask second=hand({"SA","SQ","S9","CA","CK","CJ","DK","D7","HA","H8"});
const Mask third=hand({"ST","S8","DJ","DT","HK","HQ","HJ","HT","H9","H7"});
const Mask dead=hand({"SJ","S7"});
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
enum class Action {Pass,Whist,Half,Return};
enum class Stage {First,SecondAfterPass,SecondAfterWhist,ReturnOffer,Done};
enum class End {None,BothWhist,FirstWhist,SecondWhist,HalfAccepted,Returned,Uncontested};
// Scope: sequential whisting on six/seven, no dealer return, no optional
// whist-pass-half extension. The initial passer cannot return after full whist.
struct Protocol{
 Stage stage=Stage::First;End end=End::None;int level;
 explicit Protocol(int l):level(l){check(l==6||l==7,"junior contract only");}
 bool allowed(Action a) const {
 switch(stage){
 case Stage::First:return a==Action::Pass||a==Action::Whist;
 case Stage::SecondAfterPass:return a==Action::Pass||a==Action::Whist||a==Action::Half;
 case Stage::SecondAfterWhist:return a==Action::Pass||a==Action::Whist;
 case Stage::ReturnOffer:return a==Action::Pass||a==Action::Return;
 case Stage::Done:return false;
 }return false;}
 void say(Action a){check(allowed(a),"illegal whist transition");switch(stage){
 case Stage::First:stage=a==Action::Pass?Stage::SecondAfterPass:Stage::SecondAfterWhist;return;
 case Stage::SecondAfterPass:if(a==Action::Half){stage=Stage::ReturnOffer;return;}end=a==Action::Whist?End::SecondWhist:End::Uncontested;break;
 case Stage::SecondAfterWhist:end=a==Action::Whist?End::BothWhist:End::FirstWhist;break;
 case Stage::ReturnOffer:end=a==Action::Return?End::Returned:End::HalfAccepted;break;
 case Stage::Done:break;
 }stage=Stage::Done;}
};
int score3(const c::Ledger& l,int i,int co){int a=(i+1)%3,b=(i+2)%3;return 10*((co==2?2:1)*(2*l.pool[i]-l.pool[a]-l.pool[b])+l.mountain[a]+l.mountain[b]-2*l.mountain[i])+3*(l.whists[i][a]+l.whists[i][b]-l.whists[a][i]-l.whists[b][i]);}
std::array<int,3> scores(const c::Ledger& l,int co){std::array<int,3>s{};for(int i=0;i<3;++i)s[i]=score3(l,i,co);check(s[0]+s[1]+s[2]==0,"zero sum");return s;}
c::Ledger half(int level,int co){c::Ledger l;int price=2*(level-5),stake=price*(co==2?2:1);l.pool[0]=price;l.whists[2][0]=stake*(level==6?2:1);return l;}
// The source says 16/24/32 for the returning defender. Model this as all
// trick payments plus his consolation, with the displaced half-whister
// excluded from consolation, as in the gentleman-whist code's half exception.
// Also compare ordinary full split and retain-consolation alternatives.
c::Ledger returned(int t,int co,int profile){
 auto l=c::settlement(0,c::rank(6,3),2,{t,10-t,0},true,static_cast<c::Convention>(co));
 if(!profile)return l;
 int stake=co==2?4:2,shortfall=std::max(0,6-t),consolation=co==1?10:stake;
 l.whists[1][0]=stake*(10-t)+consolation*shortfall;
 l.whists[2][0]=profile==2?consolation*shortfall:0;
 return l;
}
c::Ledger actual(int t,int co){return c::settlement(0,c::rank(6,3),4,{t,0,10-t},true,static_cast<c::Convention>(co));}
void protocol(){
 using A=Action;using E=End;
 for(int lev:{6,7}){
 Protocol a(lev);check(!a.allowed(A::Half)&&!a.allowed(A::Return),"initial restrictions");a.say(A::Pass);a.say(A::Whist);check(a.end==E::SecondWhist&&!a.allowed(A::Return),"full whist bars return");
 Protocol b(lev);b.say(A::Pass);b.say(A::Half);check(!b.allowed(A::Whist)&&!b.allowed(A::Half),"return restrictions");auto h=b;b.say(A::Return);h.say(A::Pass);check(b.end==E::Returned&&h.end==E::HalfAccepted,"half paths");
 Protocol q(lev);q.say(A::Whist);check(!q.allowed(A::Half),"no half after full whist in scoped variant");auto z=q;q.say(A::Pass);z.say(A::Whist);check(q.end==E::FirstWhist&&z.end==E::BothWhist,"first whist paths");
 auto l=half(lev,2);check(l.whists[2][0]==8&&l.pool[0]==2*(lev-5),"half payment");
 }
 std::cout<<"PROTOCOL [6,7]\n";
}
Position make(Mask f,Mask s,Mask t){Position p;p.hand={f,s,t};p.leader=0;p.declarer=0;p.trump=3;check(std::popcount(f)==10&&std::popcount(s)==10&&std::popcount(t)==10&&!(f&s)&&!(f&t)&&!(s&t),"inventory");validate(p);return p;}
void historical(){
 check((first|second|third|dead)==~Mask(0)&&std::popcount(dead)==2&&!((first|second|third)&dead),"32 cards");
 c::Auction a(0);a.say(0);a.say(1);a.say(-1);a.say(1);a.say(-1);check(a.finished&&a.owner==0&&a.contract_allowed(c::rank(6,3)),"source auction");
 auto p=make(first,second,third);int root=optimized(p);check(root==optimized_uncached(p),"historical differential");std::cout<<"ROOT "<<root<<"\n";
 for(Mask m=first;m;m&=m-1){int x=std::countr_zero(m);auto [q,g]=play(p,x);int t=g+optimized(q);check(t==g+optimized_uncached(q),"lead differential");std::cout<<"LEAD ["<<x<<","<<t<<"]\n";}
 int gained=0;for(auto s:{"DA","D7","DT"}){int x=card(s);check(legal(p)&bit(x),"source trick");auto [q,g]=play(p,x);p=q;gained+=g;}
 int v=gained+optimized(p);check(v==gained+optimized_uncached(p),"prefix differential");std::cout<<"PREFIX ["<<gained<<","<<v<<"]\n";
 // A legal completion with exactly five declarer tricks, if possible.
 auto seek=[&](auto&& self,Position q,int n,std::vector<int>& path,uint64_t& nodes)->bool{
 if(++nodes>200000)return false;if(n>5)return false;
 if(!(q.hand[0]|q.hand[1]|q.hand[2]))return n==5;
 for(Mask m=legal(q);m;m&=m-1){int x=std::countr_zero(m);auto [r,g]=play(q,x);path.push_back(x);if(self(self,r,n+g,path,nodes))return true;path.pop_back();if(nodes>200000)break;}return false;};
 std::vector<int> path;uint64_t nodes=0;bool found=seek(seek,p,gained,path,nodes);check(found,"five-trick concession witness");auto q=p;int n=gained;for(int x:path){check(legal(q)&bit(x),"witness replay");auto [r,g]=play(q,x);q=r;n+=g;}check(n==5&&!(q.hand[0]|q.hand[1]|q.hand[2]),"witness total");std::cout<<"WITNESS ";arr(path);std::cout<<"\n";
 auto l=actual(5,2);check(l.whists[1][0]==14&&l.whists[2][0]==14,"source direct payments");check(score3(l,1,2)==82&&score3(l,2,2)==82,"source rounded 27");
 for(int t:{6,5,4})check(returned(t,2,1).whists[1][0]==16+8*(6-t),"source return whists");
 for(int co=0;co<3;++co){
 std::cout<<"HALF ["<<co<<",";arr(scores(half(6,co),co));std::cout<<"]\n";
 for(int t=0;t<=10;++t){auto z=actual(t,co);std::cout<<"ACTUAL ["<<co<<","<<t<<","<<z.whists[1][0]<<","<<z.whists[2][0]<<",";arr(scores(z,co));std::cout<<"]\n";
 for(int profile=0;profile<3;++profile){auto y=returned(t,co,profile);std::cout<<"RETURN ["<<co<<","<<t<<","<<profile<<","<<y.whists[1][0]<<","<<y.whists[2][0]<<",";arr(scores(y,co));std::cout<<"]\n";}}
 }
}
Mask draw(Mask pool,int n,std::mt19937_64& rng){std::vector<int>a;for(Mask m=pool;m;m&=m-1)a.push_back(std::countr_zero(m));Mask h=0;for(int j=0;j<n;++j){std::uniform_int_distribution<int>d(j,int(a.size())-1);std::swap(a[j],a[d(rng)]);h|=bit(a[j]);}return h;}
// Weak defender's own ten fixed. Two illustrative priors, no true hidden
// hands or actual dead cards used as inputs. Fixed return-vs-accept branches,
// not an opponent prediction. DD continuations only.
void pilot(){
 for(int model=0;model<2;++model){std::mt19937_64 rng(202612060175005ULL+model);int attempts=0;
 for(int i=0;i<128;++i){Mask s,d;do{s=draw(~third,10,rng);d=draw(~(third|s),2,rng);check(++attempts<2000000,"bounded model");}while(model&&(std::popcount(s&hand({"CA","CK","CQ","CJ"}))<2||std::popcount(s&hand({"SA","SK","SQ","SJ","HA","HK","HQ","HJ","DA","DK","DQ","DJ","CA","CK","CQ","CJ"}))<5));
 auto p=make(~(third|s|d),s,third);int t=optimized(p);if(i==0)check(t==optimized_uncached(p),"sample differential");
 std::cout<<"DRAW {\"model\":"<<model<<",\"i\":"<<i<<",\"second\":"<<s<<",\"dead\":"<<d<<",\"dd\":"<<t<<",\"actual\":";arr(scores(actual(t,2),2));std::cout<<",\"half\":";arr(scores(half(6,2),2));std::cout<<",\"return\":";arr(scores(returned(t,2,1),2));std::cout<<",\"ordinary_return\":";arr(scores(returned(t,2,0),2));std::cout<<",\"keep_consolation\":";arr(scores(returned(t,2,2),2));std::cout<<"}\n";}
 std::cout<<"MODEL ["<<model<<","<<attempts<<"]\n";
 }
}
int main(){protocol();historical();pilot();std::cout<<"AK-B-005 VERIFIED\n";}
