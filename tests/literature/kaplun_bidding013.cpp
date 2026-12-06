// AK-B-013, Kaplun p.186. Paired price sensitivity, actor-local pass policies.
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
const Mask hero=hand({"S7","S9","ST","SQ","C7","C8","CK","CA","D9","DQ"});
const Mask second=hand({"SJ","SK","CT","CQ","D7","DK","DA","H7","HT","HA"});
const Mask third=hand({"S8","SA","CJ","D8","DT","DJ","H8","H9","HQ","HK"});
const Mask talon=hand({"HJ","C9"});
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
std::vector<Mask> pairs(Mask h){std::vector<Mask> v;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)v.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));return v;}
TableDeal make(Mask t,Mask f){TableDeal d;d.leader=0;d.talon=t;d.hands={hero,f,~(hero|t|f)};check(std::popcount(t)==2&&std::popcount(f)==10&&std::popcount(d.hands[2])==10&&!(f&(hero|t))&&!(hero&t),"inventory");return d;}
c::Raspas start(TableDeal d,bool reverse){int a=std::countr_zero(d.talon),b=std::countr_zero(d.talon&~bit(a));d.own_order.resize(12);d.own_order[10]=reverse?b:a;d.own_order[11]=reverse?a:b;return c::raspas(d,c::Convention::Leningrad);}
int score3(const c::Ledger& l){return 10*(2*(2*l.pool[0]-l.pool[1]-l.pool[2])+l.mountain[1]+l.mountain[2]-2*l.mountain[0])+3*(l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0]);}
int bidscore(int t){return score3(c::settlement(0,c::rank(6,0),2,{t,10-t,0},true,c::Convention::Leningrad));}
int defscore(int t){return score3(c::settlement(1,c::rank(6,0),1,{10-t,t,0},true,c::Convention::Leningrad));}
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
// Existence of the printed concession, not a reconstruction of actual discard.
bool completion(Position p,std::array<int,3> count,std::vector<int>& path,uint64_t& nodes){
 if(++nodes>200000)return false;constexpr std::array<int,3> goal{7,3,0};
 for(int s=0;s<3;++s)if(count[s]>goal[s])return false;
 if(!(p.hand[0]|p.hand[1]|p.hand[2]))return count==goal;
 for(Mask m=legal(p);m;m&=m-1){int x=std::countr_zero(m);auto [q,g]=play(p,x);auto n=count;if(q.table.empty())++n[q.leader];path.push_back(x);if(completion(q,n,path,nodes))return true;path.pop_back();if(nodes>200000)break;}
 return false;
}
void historical(){
 auto d=make(talon,second);check(d.hands[2]==third,"source inventory");
 auto a=c::Auction(0);auto pass=a;pass.say(-1);pass.say(-1);pass.say(-1);check(pass.finished&&pass.owner==-1,"all pass");
 a.say(0);a.say(-1);a.say(-1);check(a.finished&&a.owner==0&&a.contract_allowed(c::rank(6,3)),"source auction");
 auto b=c::Auction(0);b.say(-1);b.say(0);b.say(-1);check(b.finished&&b.owner==1,"opponent bid");
 int prefix_count=0,compatible=0,unresolved=0;
 for(int dec:{0,1})for(int m=0;m<5;++m){
  int best=-1,n=0;Mask bd=0;for(auto dead:pairs(d.hands[dec]|talon)){
   auto p=c::contract(d,dec,c::rank(6,m),dead);int t=optimized(p);n+=t>=6;if(t>best){best=t;bd=dead;}
   if(dec!=0||m!=3)continue;
   bool legal_prefix=true;std::array<int,3> count{};
   for(auto s:{"CA","CT","CJ"}){int x=card(s);if(!(legal(p)&bit(x))){legal_prefix=false;break;}auto [q,g]=play(p,x);p=q;if(q.table.empty())++count[q.leader];}
   if(!legal_prefix)continue;++prefix_count;check(count==std::array<int,3>{1,0,0},"printed trick");
   int dd=optimized(p);check(dd==optimized_uncached(p),"prefix DD differential");
   std::vector<int> path;uint64_t nodes=0;bool found=completion(p,count,path,nodes);
   if(found){++compatible;auto q=p;auto nn=count;for(int x:path){check(legal(q)&bit(x),"completion replay");q=play(q,x).first;if(q.table.empty())++nn[q.leader];}check(nn==std::array<int,3>{7,3,0},"completion totals");}
   else if(nodes>200000)++unresolved;
   std::cout<<"CONCESSION {\"discard\":"<<dead<<",\"root\":"<<t<<",\"after_lead\":"<<dd+1<<",\"found\":"<<found<<",\"nodes\":"<<nodes<<",\"path\":";arr(path);std::cout<<"}\n";
  }
  check(best==optimized_uncached(c::contract(d,dec,c::rank(6,m),bd)),"historical DD differential");
  std::cout<<"HIST ["<<dec<<","<<m<<","<<best<<","<<n<<","<<bd<<"]\n";
  if(dec==1)std::cout<<"DEFENCE ["<<m<<","<<best<<","<<defscore(best)<<"]\n";
 }
 check(compatible>0,"source concession legal witness");
 std::cout<<"COMPATIBILITY ["<<prefix_count<<","<<compatible<<","<<unresolved<<"]\n";
 for(int rev=0;rev<2;++rev){
  auto q=start(d,rev);std::vector<int> path;uint64_t nodes=0;bool found=seek(q,path,nodes,0);
  std::array<int,3> result{};if(found){auto z=q;for(int x:path)c::play_raspas(z,x);check(z.played==30&&z.tricks[0]==0,"zero witness replay");result=z.tricks;}
  std::cout<<"SEARCH {\"reverse\":"<<rev<<",\"found\":"<<found<<",\"nodes\":"<<nodes<<",\"tricks\":";arr(result);std::cout<<",\"path\":";arr(path);std::cout<<"}\n";
  for(int policy=0;policy<2;++policy){auto x=rgame(d,rev,policy);std::cout<<"HIST_RASPAS ["<<rev<<","<<policy<<","<<x.tricks[0]<<","<<x.tricks[1]<<","<<x.tricks[2]<<"]\n";}
 }
 auto z=start(d,false);z.tricks={0,5,5};check(bidscore(7)==64&&passscore(z,0,false)==280&&passscore(z,0,true)==240,"source financial numbers");
 for(unsigned s=0;s<3;++s)std::cout<<"PRICE ["<<2*(s+1)<<","<<bidscore(7)<<","<<passscore(z,s,false)<<","<<passscore(z,s,true)<<"]\n";
}
Mask draw(Mask pool,int n,std::mt19937_64& rng){std::vector<int> a;for(Mask m=pool;m;m&=m-1)a.push_back(std::countr_zero(m));Mask h=0;for(int j=0;j<n;++j){std::uniform_int_distribution<int> p(j,int(a.size())-1);std::swap(a[j],a[p(rng)]);h|=bit(a[j]);}return h;}
struct Plan{int mode=0;Mask dead=0;int score=-1000000;};
Plan select(Mask t,const std::array<Mask,4>& train){
 Plan best;auto ds=pairs(hero|t);
 for(int m=0;m<5;++m){auto a=ds;std::sort(a.begin(),a.end(),[&](Mask x,Mask y){int u=c::strength((hero|t)&~x,m),v=c::strength((hero|t)&~y,m);return u!=v?u>v:x<y;});
  for(unsigned j=0;j<2;++j){int sum=0;for(auto f:train)sum+=bidscore(optimized(c::contract(make(t,f),0,c::rank(6,m),a[j])));if(sum>best.score)best={m,a[j],sum};}}
 return best;
}
int main(){
 historical();std::mt19937_64 outer(202612060186013ULL),inner(202612060187013ULL);
 constexpr int N=128;for(int i=0;i<N;++i){
  Mask t=draw(~hero,2,outer),f=draw(~(hero|t),10,outer);auto d=make(t,f);
  std::array<Mask,4> train{};for(auto& x:train)x=draw(~(hero|t),10,inner);
  auto p=select(t,train);auto pos=c::contract(d,0,c::rank(6,p.mode),p.dead);int dd=optimized(pos);if(i==0)check(dd==optimized_uncached(pos),"pilot solver crosscheck");
  c::Auction a(0);a.say(-1);int sb=c::bid_bot(a,d.hands[1]);bool fpass=sb==-1;a.say(-1);bool tpass=c::bid_bot(a,d.hands[2])==-1;c::Auction b(0);b.say(0);bool fbpass=c::bid_bot(b,d.hands[1])==-1;b.say(-1);bool tbpass=c::bid_bot(b,d.hands[2])==-1;
  c::Auction cb(0);cb.say(-1);cb.say(0);bool opp_proxy=sb==0&&c::bid_bot(cb,d.hands[2])==-1;
  // Forced opponent 6S with an own-twelve-only strength discard, not
  // a calibrated prediction of final declaration. Same held-out deal.
  Mask od=c::discard_bot(d.hands[1]|t,c::rank(6,0),202612060188013ULL+i);
  int oppdd=optimized(c::contract(d,1,c::rank(6,0),od));
  bool rev=outer()&1;auto r0=rgame(d,rev,0),r1=rgame(d,rev,1);
  std::cout<<"DRAW {\"i\":"<<i<<",\"talon\":"<<t<<",\"second\":"<<f<<",\"mode\":"<<p.mode<<",\"dead\":"<<p.dead<<",\"dd\":"<<dd<<",\"bid\":"<<bidscore(dd)<<",\"proxy\":"<<(fpass&&tpass&&fbpass&&tbpass)<<",\"opp_proxy\":"<<opp_proxy<<",\"opp_dd\":"<<oppdd<<",\"defence\":"<<defscore(oppdd)<<",\"tr0\":";arr(r0.tricks);std::cout<<",\"tr1\":";arr(r1.tricks);
  for(int pol=0;pol<2;++pol)for(int zero=0;zero<2;++zero){std::cout<<",\"p"<<pol<<"z"<<zero<<"\":[";for(unsigned s=0;s<3;++s){if(s)std::cout<<",";std::cout<<passscore(pol?r1:r0,s,zero);}std::cout<<"]";}
  std::cout<<"}\n";
 }
 std::cout<<"AK-B-013 VERIFIED\n";
}
