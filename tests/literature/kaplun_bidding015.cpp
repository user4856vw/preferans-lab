// AK-B-015, Kaplun p.188. Paired price sensitivity, actor-local pass policies.
#include "competitive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <numeric>
#include <random>
#include <stdexcept>
#include <tuple>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
void check(bool x,const char* s){if(!x)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(8*a+b);}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask hero=hand({"ST","HK","HJ","H9","H8","DA","DJ","CK","CQ","CJ"});
const Mask first=hand({"SA","SK","SQ","SJ","H7","DQ","D7","CA","CT","C9"});
const Mask third=hand({"S9","HA","HQ","HT","DK","DT","D9","D8","C8","C7"});
const Mask talon=hand({"S7","S8"}),useful=hand({"HA","HQ","CA"});
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
std::vector<Mask> pairs(Mask h){std::vector<Mask> v;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)v.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));return v;}
TableDeal make(Mask t,Mask f){TableDeal d;d.leader=0;d.talon=t;d.hands={f,hero,~(hero|t|f)};check(std::popcount(t)==2&&std::popcount(f)==10&&std::popcount(d.hands[2])==10&&!(f&(hero|t))&&!(hero&t),"inventory");return d;}
c::Raspas start(TableDeal d,bool reverse){int a=std::countr_zero(d.talon),b=std::countr_zero(d.talon&~bit(a));d.own_order.resize(12);d.own_order[10]=reverse?b:a;d.own_order[11]=reverse?a:b;return c::raspas(d,c::Convention::Leningrad);}
int score3(const c::Ledger& l){return 10*(2*(2*l.pool[1]-l.pool[0]-l.pool[2])+l.mountain[0]+l.mountain[2]-2*l.mountain[1])+3*(l.whists[1][0]+l.whists[1][2]-l.whists[0][1]-l.whists[2][1]);}
int bidscore(int t){return score3(c::settlement(1,c::rank(7,0),4,{0,t,10-t},true,c::Convention::Leningrad));}
int passscore(const c::Raspas& r,unsigned streak,bool fullmount){return score3(c::raspas_settlement(r,streak,fullmount?std::array<int,3>{6,6,6}:std::array<int,3>{0,0,0}));}
int rmove(Mask own,int led,const std::vector<int>& table,int policy){
 Mask m=led<0?own:own&(Mask(255)<<(8*led));if(!m)m=own;int win=-1;
 for(int x:table)if(x/8==led&&(win<0||x<win))win=x;
 int best=-1;std::tuple<int,int,int> qbest{-1,-100,-100};
 for(;m;m&=m-1){int x=std::countr_zero(m);bool duck=led>=0&&(x/8!=led||(win>=0&&x>win));int rank=x%8;
  auto q=std::tuple{int(duck),duck&&policy==0?7-rank:rank,policy==1?-std::popcount(own&(Mask(255)<<(8*(x/8)))):0};
  if(best<0||q>qbest){qbest=q;best=x;}}
 check(best>=0,"actor-local move");return best;
}
c::Raspas rgame(TableDeal d,bool rev,int policy){auto r=start(d,rev);while(r.played<30){int x=rmove(r.p.hand[r.p.next()],c::led_suit(r),r.p.table,policy);check(c::legal_raspas(r)&bit(x),"policy legality");c::play_raspas(r,x);}check(std::accumulate(r.tricks.begin(),r.tricks.end(),0)==10,"pass totals");return r;}
// Cooperative full-information existence search, not a strategic guarantee.
bool seek(c::Raspas r,std::vector<int>& path,uint64_t& nodes,int target){
 if(++nodes>200000)return false;
 if(r.tricks[1]>target)return false;
 if(r.played==30)return r.tricks[1]==target;
 auto m=c::legal_raspas(r);int preferred=rmove(r.p.hand[r.p.next()],c::led_suit(r),r.p.table,0);
 std::vector<int> v{preferred};for(;m;m&=m-1){int x=std::countr_zero(m);if(x!=preferred)v.push_back(x);}
 for(int x:v){auto q=r;c::play_raspas(q,x);path.push_back(x);if(seek(q,path,nodes,target))return true;path.pop_back();if(nodes>200000)break;}return false;
}
struct R4{
 std::array<Mask,3> h;std::array<int,2> t;int l=0,r=0;std::vector<int> tab;std::array<int,4> count{};
 int actor()const{return (l+int(tab.size()))%3;}
 int led()const{return r<2?t[r]/8:tab.empty()?-1:tab[0]/8;}
 Mask moves()const{Mask m=h[actor()];int s=led();Mask f=s<0?0:m&(255u<<(8*s));return f?f:m;}
 void playcard(int x){check(r<10&&(moves()&bit(x)),"R4 illegal");int s=led();if(s<0)s=x/8;h[actor()]^=bit(x);tab.push_back(x);
  if(tab.size()==3){int best=r<2?t[r]:tab[0],w=r<2?3:l;for(int j=0;j<3;++j)if(tab[j]/8==s&&tab[j]<best){best=tab[j];w=(l+j)%3;}++count[w];++r;tab.clear();l=r<=2?0:w;check(l<3,"dealer cannot lead after talon");}
 }
};
R4 rstart(const TableDeal& d,bool reverse){auto a=std::countr_zero(d.talon),b=std::countr_zero(d.talon&~bit(a));return {d.hands,{reverse?b:a,reverse?a:b}};}
// A policy sees own remaining hand, led suit and current trick (including
// the currently exposed talon card), never the unrevealed talon or others.
int rmove4(Mask own,int led,int current,const std::vector<int>& tab,int policy){
 Mask m=led<0?own:own&(255u<<(8*led));if(!m)m=own;
 int w=current;for(auto x:tab)if(x/8==led&&(w<0||x<w))w=x;
 int best=-1;std::tuple<int,int,int> score{-1,-100,-100};
 for(;m;m&=m-1){int x=std::countr_zero(m);bool loses=w>=0&&(x/8!=led||x>w);int r=x%8;
  // When able to duck, shed highest losing card (policy0) or lowest (1).
  // Otherwise play lowest. On own lead prefer low card; policy1 also
  // prefers shorter suit among equal ranks. No tuning to this fixture.
  auto q=std::tuple{int(loses),loses&&policy==0?7-r:r,policy==1?-std::popcount(own&(255u<<(8*(x/8)))):0};
  if(best<0||q>score){best=x;score=q;}}
 check(best>=0,"R4 policy");return best;
}
std::array<int,4> rgame4(const TableDeal& d,bool rev,int policy){auto r=rstart(d,rev);while(r.r<10){int exposed=r.r<2?r.t[r.r]:-1;int x=rmove4(r.h[r.actor()],r.led(),exposed,r.tab,policy);r.playcard(x);}
 check(std::accumulate(r.count.begin(),r.count.end(),0)==10,"R4 count");return r.count;}

// Research-only surrender, not ordinary played contract or uncontested win.
// Assumption: 3 undertricks at minimum level, no defensive whist entries.
int surrender3(){c::Ledger l;l.mountain[1]=3*2*(2*(7-5));return score3(l);}
bool seek4(R4 r,std::vector<int>& path,uint64_t& nodes,int target){
 if(++nodes>200000)return false;
 if(r.count[1]>target)return false;
 if(r.r==10)return r.count[1]==target;
 for(Mask m=r.moves();m;m&=m-1){int x=std::countr_zero(m);auto q=r;q.playcard(x);path.push_back(x);if(seek4(q,path,nodes,target))return true;path.pop_back();if(nodes>200000)break;}
 return false;
}
void historical(){
 auto d=make(talon,first);check(d.hands[2]==third,"full inventory");
 c::Auction a(0,c::rank(7,0));a.say(-1);auto b=a;b.say(-1);b.say(-1);check(b.finished&&b.owner==-1,"all pass");
 a.say(c::rank(7,0));a.say(-1);check(a.finished&&a.owner==1,"source auction");
 check(surrender3()==-480&&surrender3()!=bidscore(4),"surrender not played");
 std::cout<<"SURRENDER ["<<surrender3()<<","<<bidscore(4)<<"]\n";
 for(int m=0;m<5;++m){int best=-1,n=0;Mask bd=0;for(auto dead:pairs(hero|talon)){auto p=c::contract(d,1,c::rank(7,m),dead);int t=optimized(p);n+=t>=7;if(t>best){best=t;bd=dead;}}
 check(best==optimized_uncached(c::contract(d,1,c::rank(7,m),bd)),"historical DD differential");std::cout<<"HIST ["<<m<<","<<best<<","<<n<<","<<bd<<"]\n";}
 for(int rev=0;rev<2;++rev){
  for(int target:{2,3}){
   auto r=start(d,rev);std::vector<int> p;uint64_t nodes=0;bool found=seek(r,p,nodes,target);std::array<int,3> n{};
   if(found){for(int x:p)c::play_raspas(r,x);check(r.played==30&&r.tricks[1]==target,"R3 witness");n=r.tricks;}
   std::cout<<"SEARCH3 {\"reverse\":"<<rev<<",\"target\":"<<target<<",\"found\":"<<found<<",\"nodes\":"<<nodes<<",\"tricks\":";arr(n);std::cout<<",\"path\":";arr(p);std::cout<<"}\n";
   auto q=rstart(d,rev);p.clear();nodes=0;found=seek4(q,p,nodes,target);std::array<int,4> n4{};
   if(found){for(int x:p)q.playcard(x);check(q.r==10&&q.count[1]==target,"R4 witness");n4=q.count;}
   std::cout<<"SEARCH4 {\"reverse\":"<<rev<<",\"target\":"<<target<<",\"found\":"<<found<<",\"nodes\":"<<nodes<<",\"tricks\":";arr(n4);std::cout<<",\"path\":";arr(p);std::cout<<"}\n";
  }
  for(int pol=0;pol<2;++pol){auto r=rgame(d,rev,pol);auto q=rgame4(d,rev,pol);std::cout<<"HIST_RASPAS {\"reverse\":"<<rev<<",\"policy\":"<<pol<<",\"three\":";arr(r.tricks);std::cout<<",\"four\":";arr(q);std::cout<<"}\n";}
 }
 // All nonzero opponents: no zero bonus. Exact accounting for modeled 3 seats.
 for(int t:{2,3,6})for(unsigned j=0;j<3;++j){auto r=start(d,false);r.tricks={1,t,9-t};int s=passscore(r,j,true);check(s==10*int(2*(j+1))*(10-3*t),"raspas formula");
 // Four-seat mountain-only sensitivity: assume all ten tricks counted,
 // equal division of total mountain, no other credits or dealer transfers.
 int four4=10*int(2*(j+1))*(10-4*t);
 std::cout<<"PRICE ["<<2*(j+1)<<","<<t<<","<<s<<","<<four4<<"]\n";}
 check(10*6*(10-18)==-480,"source six-trick loss");
}
Mask draw(Mask pool,int n,std::mt19937_64& rng){std::vector<int> a;for(Mask m=pool;m;m&=m-1)a.push_back(std::countr_zero(m));Mask h=0;for(int j=0;j<n;++j){std::uniform_int_distribution<int> p(j,int(a.size())-1);std::swap(a[j],a[p(rng)]);h|=bit(a[j]);}return h;}
struct Plan{int mode=0;Mask dead=0;int score=-1000000;};
Plan select(Mask t,const std::array<Mask,4>& train){
 Plan best;auto ds=pairs(hero|t);
 for(int m=0;m<5;++m){auto a=ds;std::sort(a.begin(),a.end(),[&](Mask x,Mask y){int u=c::strength((hero|t)&~x,m),v=c::strength((hero|t)&~y,m);return u!=v?u>v:x<y;});
  for(unsigned j=0;j<2;++j){int sum=0;for(auto f:train)sum+=bidscore(optimized(c::contract(make(t,f),1,c::rank(7,m),a[j])));if(sum>best.score)best={m,a[j],sum};}}
 return best;
}

// 4 training worlds per talon; freeze contract and surrender option before
// 8 fresh heldout worlds. No actual historical allocation injected.
void census(){
 std::mt19937_64 trainrng(202612060188015ULL),testrng(202612060189015ULL);
 std::array<int,3> cats{};int id=0;
 for(Mask t:pairs(~hero)){int cat=std::popcount(t&useful);++cats[cat];std::array<Mask,4> train{};for(auto& x:train)x=draw(~(hero|t),10,trainrng);
 auto p=select(t,train);bool surrender=p.score<4*surrender3();int n=0,total=0;
 for(int k=0;k<8;++k){Mask f=draw(~(hero|t),10,testrng);auto pos=c::contract(make(t,f),1,c::rank(7,p.mode),p.dead);int dd=optimized(pos);
 if(k==0&&id%32==0)check(dd==optimized_uncached(pos),"census differential");
 n+=dd>=7;total+=dd;
 std::cout<<"TALON {\"id\":"<<id<<",\"draw\":"<<k<<",\"talon\":"<<t<<",\"category\":"<<cat<<",\"mode\":"<<p.mode<<",\"dead\":"<<p.dead<<",\"dd\":"<<dd<<",\"played\":"<<bidscore(dd)<<",\"surrender\":"<<surrender<<",\"chosen\":"<<(surrender?surrender3():bidscore(dd))<<"}\n";}
 std::cout<<"TALON_SUM ["<<id++<<","<<cat<<","<<n<<","<<total<<","<<surrender<<"]\n";
 }
 check(id==231&&cats==std::array<int,3>{171,57,3},"talon exact census");std::cout<<"CATEGORIES ";arr(cats);std::cout<<"\n";
}
void pilot(){
 std::mt19937_64 outer(202612060190015ULL),inner(202612060191015ULL);
 for(int i=0;i<128;++i){Mask t=draw(~hero,2,outer),f=draw(~(hero|t),10,outer);auto d=make(t,f);
 std::array<Mask,4> train{};for(auto& x:train)x=draw(~(hero|t),10,inner);auto p=select(t,train);
 auto pos=c::contract(d,1,c::rank(7,p.mode),p.dead);int dd=optimized(pos);if(i==0)check(dd==optimized_uncached(pos),"pilot differential");
 bool surrender=p.score<4*surrender3();int chosen=surrender?surrender3():bidscore(dd);
 c::Auction a(0,c::rank(7,0));bool fpass=c::bid_bot(a,d.hands[0])==-1;a.say(-1);auto b=a;b.say(-1);bool tpass=c::bid_bot(b,d.hands[2])==-1;a.say(c::rank(7,0));bool tbpass=c::bid_bot(a,d.hands[2])==-1;
 bool rev=outer()&1;auto r0=rgame(d,rev,0),r1=rgame(d,rev,1);
 auto q0=rgame4(d,rev,0),q1=rgame4(d,rev,1);
 std::cout<<"DRAW {\"i\":"<<i<<",\"talon\":"<<t<<",\"first\":"<<f<<",\"mode\":"<<p.mode<<",\"dead\":"<<p.dead<<",\"dd\":"<<dd<<",\"played\":"<<bidscore(dd)<<",\"bid\":"<<chosen<<",\"surrender\":"<<surrender<<",\"proxy\":"<<(fpass&&tpass&&tbpass)<<",\"tr0\":";arr(r0.tricks);std::cout<<",\"tr1\":";arr(r1.tricks);std::cout<<",\"four0\":";arr(q0);std::cout<<",\"four1\":";arr(q1);
 for(int pol=0;pol<2;++pol)for(int zero=0;zero<2;++zero){std::cout<<",\"p"<<pol<<"z"<<zero<<"\":[";for(unsigned s=0;s<3;++s){if(s)std::cout<<",";std::cout<<passscore(pol?r1:r0,s,zero);}std::cout<<"]";}
 std::cout<<"}\n";
 }
}
int main(){historical();census();pilot();std::cout<<"AK-B-015 VERIFIED\n";}
