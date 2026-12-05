// A3d: bounded post-pickup order selection, diagnostic synthetic auction states.
#include "contract_closed_harness.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <tuple>
#include <limits>
namespace a3d {
constexpr unsigned N=24, uniform=12, shards=12, hold_n=64, P=10;
using Key=std::pair<int,Mask>; // denomination, canonical discard
using Dist=std::array<double,11>;
using Orders=std::array<c::ContractOrder,3>;
uint64_t seed(unsigned id,unsigned purpose){return 202612120000000ULL+uint64_t(id)*10000ULL+purpose;}
struct Item{unsigned id;Mask own,twelve;int first,floor;};
int margin(Mask own,int floor){int m=-100;for(int s=0;s<5;++s)m=std::max(m,c::strength(own,s)-(19+4*(c::level(floor)-6)));return m;}
std::vector<Item> panel(){
 std::mt19937_64 rng(202612120100000ULL);std::set<Mask> used,tw;std::vector<Item> out;
 for(unsigned i=0;i<N;++i){
  int first=i%3,floor=((i/3)%2)*5;bool border=i>=uniform;
  for(unsigned t=0;;++t){
   check(t<100000,"panel cap");Mask own=misere_selection::candidate(rng);
   if(used.contains(own))continue;
   if(border&&(margin(own,floor)!=((i/6)%2?-1:0)||misere_selection::rank_gaps(own,~own)<=11))continue;
   std::vector<int> rest;for(Mask m=~own;m;m&=m-1)rest.push_back(std::countr_zero(m));
   std::shuffle(rest.begin(),rest.end(),rng);Mask twelve=own|bit(rest[0])|bit(rest[1]);
   if(tw.contains(twelve))continue;
   used.insert(own);tw.insert(twelve);out.push_back({i,own,twelve,first,floor});break;
  }
 }return out;
}
c::Auction auction(const Item& x){
 c::Auction a(x.first,x.floor);
 while(!a.finished){if(a.turn==0&&a.owner<0)a.say(x.floor);else a.say(c::pass);}
 check(a.owner==0&&a.high==x.floor,"synthetic auction");return a;
}
Key key(Mask twelve,c::ContractOrder o){return {c::mode(o.bid),c::canonical_discard(twelve,o.discard)};}
std::vector<int> levels(const c::Auction& a,int m){std::vector<int> out;for(int b=0;b<=c::last_bid;++b)if(a.contract_allowed(b)&&c::mode(b)==m)out.push_back(b);return out;}
uint64_t binom(int n,int k){if(k<0||k>n)return 0;uint64_t a=1;for(int j=1;j<=k;++j)a=a*(n-j+1)/j;return a;}
// A3c marginal cashability model, used only for candidate ranking.
Dist suit_cash(unsigned own,unsigned unknown){
 Dist p{};int u=std::popcount(unknown);double denom=binom(20,10);
 for(unsigned x=unknown;;x=(x-1)&unknown){
  unsigned y=unknown^x,h=own;int k=0;
  auto reply=[](unsigned& m,int led){if(!m)return false;int low=31-std::countl_zero(m);if(low>led){m^=1u<<low;return false;}int high=std::countr_zero(m);m^=1u<<high;return high<led;};
  unsigned a=x,b=y;while(h){int card=std::countr_zero(h);h^=1u<<card;bool wa=reply(a,card),wb=reply(b,card);if(wa||wb)break;++k;}
  p[k]+=binom(20-u,10-std::popcount(x))/denom;if(!x)break;
 }
 check(std::abs(std::accumulate(p.begin(),p.end(),0.)-1)<1e-8,"suit mass");return p;
}
Dist cash_dist(Mask own,Mask unknown){
 Dist total{};total[0]=1;for(int s=0;s<4;++s){auto p=suit_cash((own>>(8*s))&255,(unknown>>(8*s))&255);Dist q{};
  for(int i=0;i<=10;++i)for(int j=0;i+j<=10;++j)q[i+j]+=total[i]*p[j];total=q;}
 check(std::abs(std::accumulate(total.begin(),total.end(),0.)-1)<1e-8,"joint mass");return total;
}
struct Ranked{Key k;int strength,cash;double model;};
struct Ranking{std::vector<Key> strength,analytic,fixed;Key baseline;std::array<Key,5> legacy;unsigned all=0;};
Ranking rank(const c::ContractOrderView& v,uint64_t s){
 Ranking r;r.baseline=key(v.twelve,{v.auction.high,c::discard_bot(v.twelve,v.auction.high,s)});
 std::set<Mask> ds;for(Mask a=v.twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)ds.insert(c::canonical_discard(v.twelve,bit(std::countr_zero(a))|bit(std::countr_zero(b))));
 std::map<Mask,Dist> distributions;for(auto d:ds)distributions.emplace(d,cash_dist(v.twelve&~d,~v.twelve));
 std::array<std::vector<Ranked>,5> groups;
 for(int m=0;m<5;++m){auto ls=levels(v.auction,m);check(!ls.empty(),"missing denomination");r.legacy[m]=key(v.twelve,{ls.front(),c::discard_bot(v.twelve,ls.front(),s)});
  for(auto d:ds){int lower=c::cash_certificate(v,{ls.front(),d}).lower();double val=-1e100;
   for(int b:ls){double x=0;for(int t=0;t<=10;++t)x+=distributions.at(d)[t]*c::single_whist_score3(b,t,v.convention);val=std::max(val,x);}
   groups[m].push_back({{m,d},c::strength(v.twelve&~d,m),lower,val});++r.all;
  }
 }
 auto build=[&](bool analytic){auto g=groups;for(auto& xs:g)std::sort(xs.begin(),xs.end(),[&](const Ranked& a,const Ranked& b){
  if(analytic&&a.model!=b.model)return a.model>b.model;
  if(a.strength!=b.strength)return a.strength>b.strength;
  if(a.cash!=b.cash)return a.cash>b.cash;return a.k<b.k;});
  // Start with one legacy discard per denomination, so every legal mode is represented.
  std::vector<Key> out{r.baseline};auto add=[&](Key k){if(std::find(out.begin(),out.end(),k)==out.end())out.push_back(k);};
  for(auto k:r.legacy)add(k);
  // Round-robin allocation prevents one denomination monopolizing a small budget.
  for(unsigned j=0;j<ds.size();++j)for(int m=0;m<5;++m)add(g[m][j].k);
  check(out.size()==r.all,"ranking census");return out;};
 r.strength=build(false);r.analytic=build(true);
 r.fixed.push_back(r.baseline);for(auto k:r.strength)if(k.first==r.baseline.first&&k!=r.baseline)r.fixed.push_back(k);
 return r;
}
std::vector<Key> prefix_keys(const std::vector<Key>& xs,unsigned n){return {xs.begin(),xs.begin()+std::min<unsigned>(xs.size(),n)};}
std::vector<Mask> worlds(Mask twelve,unsigned n,uint64_t s){
 std::array<int,20> rest{};unsigned i=0;for(Mask m=~twelve;m;m&=m-1)rest[i++]=std::countr_zero(m);
 check(i==20,"world size");std::mt19937_64 rng(s);std::vector<Mask> out;
 for(unsigned w=0;w<n;++w){auto a=rest;Mask m=0;for(int j=0;j<10;++j){std::uniform_int_distribution<int> pick(j,19);std::swap(a[j],a[pick(rng)]);m|=bit(a[j]);}out.push_back(m);}return out;
}
struct Batch{
 c::ContractOrderView v;std::vector<Mask> draws;std::map<Key,std::vector<int>> cache;uint64_t requests=0;
 Batch(c::ContractOrderView x,unsigned n,uint64_t s):v(x),draws(worlds(x.twelve,n,s)){}
 const std::vector<int>& get(Key k){
  auto i=cache.find(k);if(i!=cache.end())return i->second;
  auto ls=levels(v.auction,k.first);int lower=c::cash_certificate(v,{ls.front(),k.second}).lower();std::vector<int> ts;
  Position p;p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=k.first;p.hand[p.declarer]=v.twelve&~k.second;
  for(auto w:draws){int t=10;if(lower!=10){p.hand[(p.declarer+1)%3]=w;p.hand[(p.declarer+2)%3]=~v.twelve&~w;validate(p);t=optimized(p);++requests;}check(t>=lower&&t<=10,"cash certificate");ts.push_back(t);}
  return cache.emplace(k,std::move(ts)).first->second;
 }
 double score(c::ContractOrder o,c::Convention cv){double a=0;for(int t:get(key(v.twelve,o)))a+=c::single_whist_score3(o.bid,t,cv)/3.;return a/draws.size();}
};
struct Policy{std::vector<Key> keys;unsigned n;bool fixed_level=false;};
struct Fit{Orders o;uint64_t dd=0;double ms=0;};
Fit fit(const c::ContractOrderView& v,const Policy& p,uint64_t s){
 reset_solver_metrics(true);auto start=std::chrono::steady_clock::now();Batch b(v,p.n,s);
 Fit r;for(int co=0;co<3;++co){double best=-1e100;auto cv=static_cast<c::Convention>(co);
  for(auto k:p.keys)for(int bid:levels(v.auction,k.first)){
   if(p.fixed_level&&c::level(bid)!=c::level(v.auction.high))continue;
   c::ContractOrder o{bid,k.second};double q=b.score(o,cv);
   if(q>best||(q==best&&std::pair{o.bid,o.discard}<std::pair{r.o[co].bid,r.o[co].discard})){best=q;r.o[co]=o;}
  }
  check(v.auction.contract_allowed(r.o[co].bid),"fit illegal");
 }
 r.dd=b.requests;r.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 check(r.dd<=p.keys.size()*p.n,"DD cap");return r;
}
void run(const Item& it){
 auto a=auction(it);c::ContractOrderView v{it.twelve,a,c::Convention::Sochi};
 auto start=std::chrono::steady_clock::now();auto r=rank(v,seed(it.id,1));double rank_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 // Independent candidate budget arms. Every arm includes baseline key.
 std::vector<Key> legacy{r.baseline};for(auto k:r.legacy)if(std::find(legacy.begin(),legacy.end(),k)==legacy.end())legacy.push_back(k);
 std::array<Policy,P> ps{{{prefix_keys(r.fixed,8),8,true},{prefix_keys(r.fixed,8),8,false},{legacy,8,false},
  {prefix_keys(r.strength,8),4,false},{prefix_keys(r.strength,8),8,false},{prefix_keys(r.strength,16),8,false},
  {prefix_keys(r.analytic,8),4,false},{prefix_keys(r.analytic,8),8,false},{prefix_keys(r.analytic,16),8,false},{legacy,8,true}}};
 std::array<Fit,P> fs;for(unsigned p=0;p<P;++p)fs[p]=fit(v,ps[p],seed(it.id,2));
 // Differential: independently reimplement a small native batch and check its exact histogram score.
 // Native Batch and our Batch use the same common Fisher-Yates draws.
 {std::vector<c::ContractOrder> os{fs[4].o[0],fs[4].o[1]};auto x=c::evaluate_orders(v,os,8,seed(it.id,2));Batch b(v,8,seed(it.id,2));
  for(unsigned i=0;i<os.size();++i)check(std::abs(b.score(os[i],v.convention)-double(x[i].score3)/24.)<1e-9,"native batch differential");}
 // A2b comparator, unchanged budget and acceptance criteria; no actual deal input.
 Orders ref;uint64_t refdd=0;double refms=0;
 for(int co=0;co<3;++co){auto cv=static_cast<c::Convention>(co);c::ContractOrderView z{v.twelve,a,cv};
  reset_solver_metrics(true);auto t=std::chrono::steady_clock::now();auto q=c::search_order_hybrid_adaptive(z,{16,128,.05,4,128,128,512},4,seed(it.id,3));
  refdd+=q.requests();check(q.final_requests<=q.final_budget,"reference cheap cap");
  if(q.proven_optimum||q.confirmed)ref[co]=q.chosen;
  else{reset_solver_metrics(true);auto f=c::search_order_hybrid_adaptive(z,{32,512,.05,4,128,512,2048},4,seed(it.id,3));refdd+=f.requests();check(f.final_requests<=f.final_budget&&(f.proven_optimum||f.confirmed||f.chosen==f.fallback),"reference full gate");ref[co]=f.chosen;}
  refms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
 }
 // Actual concealed allocation is absent from rank/fit signatures. Project two different
 // concealed partitions to the same legal order view and rerun a bounded selector.
 auto hidden=worlds(v.twelve,2,seed(it.id,4));if(hidden[0]==hidden[1])hidden[1]=~v.twelve&~hidden[0];
 check(hidden[0]!=hidden[1],"distinct concealed allocation");
 auto project=[&](Mask h){std::array<Mask,3> hands{v.twelve,h,~v.twelve&~h};return c::ContractOrderView{hands[0],a,c::Convention::Sochi};};
 auto ra=rank(project(hidden[0]),seed(it.id,1)),rb=rank(project(hidden[1]),seed(it.id,1));
 check(ra.strength==rb.strength&&ra.analytic==rb.analytic,"rank hidden invariance");
 auto fa=fit(project(hidden[0]),ps[4],seed(it.id,2)),fb=fit(project(hidden[1]),ps[4],seed(it.id,2));
 check(fa.o==fb.o&&fa.dd==fb.dd&&fa.o==fs[4].o,"fit hidden invariance");
 // All choices frozen before holdout. Reference and policies see the same worlds.
 reset_solver_metrics(true);Batch hold(v,hold_n,seed(it.id,5));
 std::cout<<"A3D_HAND id="<<it.id<<" cohort="<<(it.id>=uniform)<<" own="<<it.own<<" twelve="<<it.twelve<<" first="<<it.first<<" floor="<<it.floor<<" keys="<<r.all<<" rank_ms="<<rank_ms<<" ref_dd="<<refdd<<" ref_ms="<<refms<<" audit=1\n";
 c::ContractOrder baseline{a.high,r.baseline.second};
 for(unsigned p=0;p<P;++p){
  std::cout<<"A3D_COST id="<<it.id<<" p="<<p<<" keys="<<ps[p].keys.size()<<" worlds="<<ps[p].n<<" dd="<<fs[p].dd<<" ms="<<fs[p].ms<<"\n";
  for(int co=0;co<3;++co){auto cv=static_cast<c::Convention>(co);auto o=fs[p].o[co],f=ref[co];auto rk=key(v.twelve,f);
   bool recall=std::find(ps[p].keys.begin(),ps[p].keys.end(),rk)!=ps[p].keys.end()&&(!ps[p].fixed_level||c::level(f.bid)==c::level(a.high));
   bool match=o.bid==f.bid&&key(v.twelve,o)==rk;
   auto& xs=hold.get(key(v.twelve,o));auto& ys=hold.get(rk);auto& bs=hold.get(key(v.twelve,baseline));
   double gain=0,delta=0,worst=0;unsigned down=0,up=0;
   for(unsigned w=0;w<hold_n;++w){double u=c::single_whist_score3(o.bid,xs[w],cv)/3.,z=c::single_whist_score3(f.bid,ys[w],cv)/3.,b=c::single_whist_score3(baseline.bid,bs[w],cv)/3.;gain+=u-b;delta+=u-z;worst=std::min(worst,u-z);down+=u<z;up+=u>z;}
   std::cout<<"A3D_CASE id="<<it.id<<" p="<<p<<" co="<<co<<" recall="<<recall<<" match="<<match<<" gain="<<gain/hold_n<<" delta="<<delta/hold_n<<" down="<<down<<" up="<<up<<" worst="<<worst<<" ref_rank_strength="<<1+std::distance(r.strength.begin(),std::find(r.strength.begin(),r.strength.end(),rk))<<" ref_rank_analytic="<<1+std::distance(r.analytic.begin(),std::find(r.analytic.begin(),r.analytic.end(),rk))<<"\n";
  }
 }
 std::cout<<"A3D_HOLD id="<<it.id<<" dd="<<hold.requests<<"\n";
}
}
int main(int argc,char** argv){check(argc==2,"shard");unsigned s=std::stoul(argv[1]);check(s<a3d::shards,"shard");std::cout<<std::setprecision(12);for(auto& it:a3d::panel())if(it.id%a3d::shards==s)a3d::run(it);std::cout<<"A3D_PASS\n";}
