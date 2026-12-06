// AK-B-011, Kaplun p.184. Paired price sensitivity, actor-local pass policies.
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
const Mask hero=hand({"ST","HA","HT","DA","DQ","DJ","DT","D8","CQ","C9"});
const Mask second=hand({"SK","SQ","S9","S8","S7","HK","H9","CA","CT","C7"});
const Mask third=hand({"SA","SJ","HQ","HJ","H8","H7","DK","D9","CK","C8"});
const Mask talon=hand({"D7","CJ"});
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
std::vector<Mask> pairs(Mask h){std::vector<Mask> v;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)v.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));return v;}
TableDeal make(Mask t,Mask f){TableDeal d;d.leader=0;d.talon=t;d.hands={hero,f,~(hero|t|f)};check(std::popcount(t)==2&&std::popcount(f)==10&&std::popcount(d.hands[2])==10&&!(f&(hero|t))&&!(hero&t),"inventory");return d;}
c::Raspas start(TableDeal d,bool reverse){int a=std::countr_zero(d.talon),b=std::countr_zero(d.talon&~bit(a));d.own_order.resize(12);d.own_order[10]=reverse?b:a;d.own_order[11]=reverse?a:b;return c::raspas(d,c::Convention::Leningrad);}
int score3(const c::Ledger& l){return 10*(2*(2*l.pool[0]-l.pool[1]-l.pool[2])+l.mountain[1]+l.mountain[2]-2*l.mountain[0])+3*(l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0]);}
int bidscore(int t){return score3(c::settlement(0,c::rank(7,0),4,{t,0,10-t},true,c::Convention::Leningrad));}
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
 if(r.tricks[0]>target)return false;
 if(r.played==30)return r.tricks[0]==target;
 auto m=c::legal_raspas(r);int preferred=rmove(r.p.hand[r.p.next()],c::led_suit(r),r.p.table,0);
 std::vector<int> v{preferred};for(;m;m&=m-1){int x=std::countr_zero(m);if(x!=preferred)v.push_back(x);}
 for(int x:v){auto q=r;c::play_raspas(q,x);path.push_back(x);if(seek(q,path,nodes,target))return true;path.pop_back();if(nodes>200000)break;}return false;
}
void historical(){
 auto d=make(talon,second);check(d.hands[2]==third,"source inventory");
 auto a=c::Auction(0,c::rank(7,0));check(a.allowed(-1)&&a.allowed(c::rank(7,0)),"escalated auction");
 auto pass=a;pass.say(-1);pass.say(-1);pass.say(-1);check(pass.finished&&pass.owner==-1,"historical all pass");
 a.say(c::rank(7,0));a.say(-1);a.say(-1);check(a.finished&&a.owner==0,"bid alternative");
 auto r=start(d,false);
 // Seat order 1/2/3 (source columns 2/3/1). Last 3 rows are legal
 // witnesses for the concession, not historical moves.
 const char* rows[10][3]={{"DT","HK","D9"},{"C9","C7","C8"},{"ST","S9","SA"},{"CQ","S8","SJ"},{"HA","CT","CK"},{"DJ","H9","DK"},{"HT","CA","H7"},{"D8","S7","H8"},{"DQ","SQ","HJ"},{"DA","SK","HQ"}};
 for(int i=0;i<10;++i){for(int j=0;j<3;++j)c::play_raspas(r,card(rows[i][r.p.next()]));if(i==6)check(r.tricks==std::array<int,3>{3,0,4},"printed prefix");}
 check(r.tricks==std::array<int,3>{6,0,4},"source concession");
 check(passscore(r,1,true)==-360&&passscore(r,1,false)==-400&&bidscore(7)==88&&bidscore(6)==-304,"source score");
 std::cout<<"RECORD ";arr(r.tricks);std::cout<<"\n";
 for(unsigned s=0;s<3;++s)std::cout<<"PRICE ["<<2*(s+1)<<","<<bidscore(7)<<","<<bidscore(6)<<","<<passscore(r,s,false)<<","<<passscore(r,s,true)<<"]\n";
 for(int m=0;m<5;++m){int best=-1,n=0;Mask bd=0;for(auto dead:pairs(hero|talon)){auto p=c::contract(d,0,c::rank(7,m),dead);int t=optimized(p);n+=t>=7;if(t>best){best=t;bd=dead;}}
  check(best==optimized_uncached(c::contract(d,0,c::rank(7,m),bd)),"historical DD differential");std::cout<<"HIST ["<<m<<","<<best<<","<<n<<","<<bd<<"]\n";}
 // Search exact trick targets below recorded 6 after first two source
 // tricks; bounded cooperative witness search, not an optimal policy.
 auto q=start(d,false);for(int i=0;i<2;++i)for(int j=0;j<3;++j)c::play_raspas(q,card(rows[i][q.p.next()]));
 for(int target=2;target<=5;++target){
  std::vector<int> path;uint64_t nodes=0;bool found=seek(q,path,nodes,target);
  std::array<int,3> result{};if(found){auto z=q;for(int x:path)c::play_raspas(z,x);check(z.played==30&&z.tricks[0]==target,"witness replay");result=z.tricks;}
  std::cout<<"SEARCH {\"target\":"<<target<<",\"found\":"<<found<<",\"nodes\":"<<nodes<<",\"tricks\":";arr(result);std::cout<<",\"path\":";arr(path);std::cout<<"}\n";
 }
 for(int policy=0;policy<2;++policy){auto x=rgame(d,false,policy);std::cout<<"HIST_RASPAS ["<<policy<<","<<x.tricks[0]<<","<<x.tricks[1]<<","<<x.tricks[2]<<"]\n";}
}
Mask draw(Mask pool,int n,std::mt19937_64& rng){std::vector<int> a;for(Mask m=pool;m;m&=m-1)a.push_back(std::countr_zero(m));Mask h=0;for(int j=0;j<n;++j){std::uniform_int_distribution<int> p(j,int(a.size())-1);std::swap(a[j],a[p(rng)]);h|=bit(a[j]);}return h;}
struct Plan{int mode=0;Mask dead=0;int score=-1000000;};
Plan select(Mask t,const std::array<Mask,4>& train){
 Plan best;auto ds=pairs(hero|t);
 for(int m=0;m<5;++m){auto a=ds;std::sort(a.begin(),a.end(),[&](Mask x,Mask y){int u=c::strength((hero|t)&~x,m),v=c::strength((hero|t)&~y,m);return u!=v?u>v:x<y;});
  for(unsigned j=0;j<2;++j){int sum=0;for(auto f:train)sum+=bidscore(optimized(c::contract(make(t,f),0,c::rank(7,m),a[j])));if(sum>best.score)best={m,a[j],sum};}}
 return best;
}
int main(){
 historical();std::mt19937_64 outer(202612060184011ULL),inner(202612060185011ULL);
 constexpr int N=128;for(int i=0;i<N;++i){
  Mask t=draw(~hero,2,outer),f=draw(~(hero|t),10,outer);auto d=make(t,f);
  std::array<Mask,4> train{};for(auto& x:train)x=draw(~(hero|t),10,inner);
  auto p=select(t,train);auto pos=c::contract(d,0,c::rank(7,p.mode),p.dead);int dd=optimized(pos);if(i==0)check(dd==optimized_uncached(pos),"pilot solver crosscheck");
  c::Auction a(0,c::rank(7,0));a.say(-1);bool fpass=c::bid_bot(a,d.hands[1])==-1;a.say(-1);bool tpass=c::bid_bot(a,d.hands[2])==-1;c::Auction b(0,c::rank(7,0));b.say(c::rank(7,0));bool fbpass=c::bid_bot(b,d.hands[1])==-1;b.say(-1);bool tbpass=c::bid_bot(b,d.hands[2])==-1;
  bool rev=outer()&1;auto r0=rgame(d,rev,0),r1=rgame(d,rev,1);
  std::cout<<"DRAW {\"i\":"<<i<<",\"talon\":"<<t<<",\"second\":"<<f<<",\"mode\":"<<p.mode<<",\"dead\":"<<p.dead<<",\"dd\":"<<dd<<",\"bid\":"<<bidscore(dd)<<",\"proxy\":"<<(fpass&&tpass&&fbpass&&tbpass)<<",\"tr0\":";arr(r0.tricks);std::cout<<",\"tr1\":";arr(r1.tricks);
  for(int pol=0;pol<2;++pol)for(int zero=0;zero<2;++zero){std::cout<<",\"p"<<pol<<"z"<<zero<<"\":[";for(unsigned s=0;s<3;++s){if(s)std::cout<<",";std::cout<<passscore(pol?r1:r0,s,zero);}std::cout<<"]";}
  std::cout<<"}\n";
 }
 std::cout<<"AK-B-011 VERIFIED\n";
}
