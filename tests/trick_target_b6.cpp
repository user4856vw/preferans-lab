// B3: independently generated isolated-suit minimax tables, allocation ablation,
// exhaustive discards and small-budget DD refinement. Not a SmartPref clone.
#define main frozen_a3d_main
#include "auction_a3d.cpp"
#undef main
namespace b3 {
using namespace a3d;
using SuitDist=std::array<double,9>;
struct Entry{std::array<std::array<SuitDist,2>,2> h{};}; // lead, model
// In this isolated-suit game exhausted hands skip; no ruffs, entries or
// outside-suit tempo. Declarer (seat 0) maximizes, defenders minimize.
// Rank zero is strongest (PreferansLab encoding).
int solve(std::array<unsigned,3> h,int leader);
int trick(std::array<unsigned,3> h,int leader,int step,int winner,int best){
 if(step==3)return (winner==0)+solve(h,winner);
 int p=(leader+step)%3;
 if(!h[p])return trick(h,leader,step+1,winner,best);
 int val=p==0?-1:9;
 for(unsigned m=h[p];m;m&=m-1){int r=std::countr_zero(m);auto a=h;a[p]^=1u<<r;
  int q=trick(a,leader,step+1,r<best?p:winner,std::min(r,best));
  val=p==0?std::max(val,q):std::min(val,q);
 }return val;
}
int solve(std::array<unsigned,3> h,int leader){
 if(!h[0])return 0;
 if(!(h[1]|h[2]))return std::popcount(h[0]);
 while(!h[leader])leader=(leader+1)%3;
 return trick(h,leader,0,-1,8);
}
class Table{
 std::array<int,65536> idx;
 std::vector<Entry> rows;
public:
 uint64_t partitions=0;
 Table(){
  idx.fill(-1);rows.reserve(3072);
  for(unsigned own=0;own<256;++own)for(unsigned dead=0;dead<256;++dead){
   if((own&dead)||std::popcount(dead)>2)continue;
   unsigned unknown=255^(own|dead);int u=std::popcount(unknown);Entry e;
   // Count integer masses exactly, then divide once per bin. Both
   // distributions have exact combinatorial denominators. In particular
   // deterministic outcomes must equal 1, not a sum of rounded fractions.
   std::array<std::array<std::array<uint64_t,9>,2>,2> counts{};
   const std::array<uint64_t,2> denom{uint64_t(1)<<u,binom(20,10)};
   for(unsigned a=unknown;;a=(a-1)&unknown){
    unsigned b=unknown^a;uint64_t w=binom(20-u,10-std::popcount(a));
    for(int l=0;l<2;++l){int t=solve({own,a,b},l?0:1);check(t>=0&&t<=std::popcount(own),"suit result");++counts[l][0][t];counts[l][1][t]+=w;}
    ++partitions;if(!a)break;
   }
   for(int l=0;l<2;++l)for(int m=0;m<2;++m){
    check(std::accumulate(counts[l][m].begin(),counts[l][m].end(),uint64_t(0))==denom[m],"exact table mass");
    for(int t=0;t<9;++t)e.h[l][m][t]=double(counts[l][m][t])/double(denom[m]);
   }
   idx[own*256+dead]=rows.size();rows.push_back(e);
  }
  check(rows.size()==3072,"table size");
  for(int m=0;m<2;++m)for(int l=0;l<2;++l){
   check(at(1,0,l,m)[1]==1,"ace");check(at(0,0,l,m)[0]==1,"empty");
   // Every uninterrupted top-card run wins all its cards regardless of lead.
   // Preserve the exact equality test for genuinely deterministic outcomes.
   for(unsigned n=0;n<=8;++n){
    unsigned own=(1u<<n)-1;
    for(unsigned dead=0;dead<256;++dead)if(!(own&dead)&&std::popcount(dead)<=2)
     check(at(own,dead,l,m)[n]==1,"top-run certificate");
   }
  }
 }
 const SuitDist& at(unsigned own,unsigned dead,int lead,int model)const{int i=idx.at(own*256+dead);check(i>=0,"invalid lookup");return rows[i].h[lead][model];}
 size_t size()const{return rows.size();}
 size_t bytes()const{return sizeof(idx)+rows.capacity()*sizeof(Entry);}
};
Dist distribution(const Table& table,Mask twelve,Mask discard,int lead,int model){
 Dist h{};h[0]=1;Mask own=twelve&~discard;
 for(int s=0;s<4;++s){auto& a=table.at((own>>(8*s))&255,(discard>>(8*s))&255,lead,model);Dist b{};
  for(int i=0;i<=10;++i)for(int j=0;j<=8&&i+j<=10;++j)b[i+j]+=h[i]*a[j];h=b;}
 check(std::abs(std::accumulate(h.begin(),h.end(),0.)-1)<1e-9,"convolution mass");return h;
}
double mean(const Dist& h){double x=0;for(int t=0;t<=10;++t)x+=t*h[t];return x;}
double tail(const Dist& h,int t){return std::accumulate(h.begin()+t,h.end(),0.);}
double rps(const Dist& p,const Dist& q){double r=0;for(int t=1;t<=10;++t){double a=tail(p,t),b=tail(q,t);r+=b*(1-a)*(1-a)+(1-b)*a*a;}return r;}
Dist histogram(const std::vector<int>& ts,unsigned n){Dist h{};for(unsigned i=0;i<n;++i)h[ts[i]]+=1./n;return h;}
struct Choice{Mask discard=0;double score=-1;unsigned n=0;double ms=0;};
Choice all_discards(const Table& table,Mask twelve,int lead,int model,bool exhaustive){
 auto start=std::chrono::steady_clock::now();Choice c;
 std::set<Mask> ds;
 if(exhaustive){for(Mask a=twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)ds.insert(bit(std::countr_zero(a))|bit(std::countr_zero(b)));check(ds.size()==66,"all discards");}
 else{std::array<std::vector<int>,4> h;for(Mask a=twelve;a;a&=a-1){int k=std::countr_zero(a);h[k/8].push_back(k);}
  for(auto& x:h)std::reverse(x.begin(),x.end()); // weakest first
  for(int s=0;s<4;++s)if(!h[s].empty()){
   if(h[s].size()>=2)ds.insert(bit(h[s][0])|bit(h[s][1]));
   for(int t=s+1;t<4;++t)if(!h[t].empty())ds.insert(bit(h[s][0])|bit(h[t][0]));}}
 for(auto d:ds){double q=mean(distribution(table,twelve,d,lead,model));if(q>c.score||(q==c.score&&d<c.discard)){c.score=q;c.discard=d;}}
 c.n=ds.size();c.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return c;
}
}
// B4 uses the frozen B3 table code above (no proprietary assets).
// Fresh synthetic post-pickup states; trick objective only.
namespace b4 {
using namespace a3d;
constexpr std::array<unsigned,6> looks{1,2,4,8,16,32};
constexpr unsigned H=128;
constexpr double alpha=.03; // 97% simultaneous confidence, NOT 3% relative error
uint64_t seed4(unsigned id,unsigned p){return 202612160000000ULL+uint64_t(id)*10000ULL+p;}
std::vector<Item> panel4(){
 std::set<Mask> used,tw;for(auto& it:panel()){used.insert(it.own);tw.insert(it.twelve);}
 std::mt19937_64 rng(202612160100000ULL);std::vector<Item> out;
 for(unsigned i=0;i<N;++i){
  int first=i%3,floor=((i/3)%2)*5;bool border=i>=uniform;
  for(unsigned t=0;;++t){
   check(t<100000,"panel cap");Mask own=misere_selection::candidate(rng);if(used.contains(own))continue;
   if(border&&(margin(own,floor)!=((i/6)%2?-1:0)||misere_selection::rank_gaps(own,~own)<=11))continue;
   std::vector<int> rest;for(Mask m=~own;m;m&=m-1)rest.push_back(std::countr_zero(m));std::shuffle(rest.begin(),rest.end(),rng);
   Mask twelve=own|bit(rest[0])|bit(rest[1]);if(tw.contains(twelve))continue;
   used.insert(own);tw.insert(twelve);out.push_back({i,own,twelve,first,floor});break;
  }
 }return out;
}
struct View{Mask twelve;c::Auction auction;};
struct Candidate{Key k;int lower;};
struct Catalogue{std::vector<Candidate> keys;std::array<Key,5> legacy;};
Catalogue candidates(const b3::Table& t,const View& v,uint64_t seed){
 Catalogue out;c::ContractOrderView z{v.twelve,v.auction,c::Convention::Sochi};
 // cash_certificate is a trick bound; convention not consulted by score.
 std::set<Mask> ds;for(Mask a=v.twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)ds.insert(c::canonical_discard(v.twelve,bit(std::countr_zero(a))|bit(std::countr_zero(b))));
 std::array<Mask,4> analytic{};
 for(int j=0;j<4;++j)analytic[j]=c::canonical_discard(v.twelve,b3::all_discards(t,v.twelve,v.auction.first==v.auction.owner,j%2,j>=2).discard);
 for(int m=0;m<5;++m){
  auto ls=levels(v.auction,m);check(!ls.empty(),"missing denomination");int bid=ls.front();
  auto base=key(v.twelve,{bid,c::discard_bot(v.twelve,bid,seed)});out.legacy[m]=base;
  auto add=[&](Key k){if(std::none_of(out.keys.begin(),out.keys.end(),[&](const Candidate& a){return a.k==k;}))
   out.keys.push_back({k,c::cash_certificate(z,{bid,k.second}).lower()});};
  add(base);for(auto d:analytic)add({m,d});
  // Same additional strength/cash-ranked alternative as B3, no financial ranking.
  std::tuple<int,int,Mask> best{-1,-1,0};bool found=false;Mask chosen=0;
  for(auto d:ds)if(d!=base.second){auto s=c::strength(v.twelve&~d,m);auto l=c::cash_certificate(z,{bid,d}).lower();
   auto q=std::tuple{s,l,~d};if(!found||q>best){best=q;chosen=d;found=true;}}
  if(found)add({m,chosen});
 }
 check(out.keys.size()>=5&&out.keys.size()<=30,"candidate cap");return out;
}
struct Snapshot{
 std::array<Key,5> chosen{};
 std::array<Dist,5> dist{};
 uint64_t dd=0,cells=0,solves=0,hits=0;
 unsigned active=0,eliminated=0;double ms=0;
};
struct Removal{unsigned look;Key loser,witness;double bound;};
class Search{
 View v;Catalogue cat;std::vector<Mask> draws;
 std::vector<std::vector<int>> cache;std::vector<bool> active;
 uint64_t dd=0,cells=0,pairs=0;
public:
 std::vector<Removal> removals;
 Search(View x,Catalogue k,uint64_t seed):v(x),cat(std::move(k)),draws(worlds(x.twelve,looks.back(),seed)),cache(cat.keys.size()),active(cat.keys.size(),true){
  for(auto a:cat.keys)for(auto b:cat.keys)if(a.k.first==b.k.first&&a.k!=b.k)++pairs;
 }
 const auto& samples()const{return cache;}
 double lower_difference(unsigned a,unsigned b,unsigned n)const{
  check(pairs&&a!=b&&cache[a].size()>=n&&cache[b].size()>=n,"paired prefix");
  double mean=0;for(unsigned i=0;i<n;++i)mean+=cache[a][i]-cache[b][i];mean/=n;
  // Each ordered pair, each fixed look: one-sided Hoeffding.
  // D=T_a-T_b in [lower_a-10,10-lower_b]. Union over all
  // ordered within-mode pairs, including those never compared.
  double width=20-cat.keys[a].lower-cat.keys[b].lower;
  double e=width*std::sqrt(std::log(double(pairs)*looks.size()/alpha)/(2.*n));
  return std::max(double(cat.keys[a].lower-10),mean-e);
 }
 Snapshot advance(unsigned look,bool prune){
  unsigned n=looks.at(look);
  for(unsigned j=0;j<cat.keys.size();++j)if(active[j]){
   auto q=cat.keys[j];auto& ts=cache[j];Position p;
   p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=q.k.first;p.hand[p.declarer]=v.twelve&~q.k.second;
   while(ts.size()<n){int t=10;if(q.lower!=10){auto h=draws[ts.size()];p.hand[(p.declarer+1)%3]=h;p.hand[(p.declarer+2)%3]=~v.twelve&~h;validate(p);t=optimized(p);++dd;}
    check(t>=q.lower&&t<=10,"cash certificate");ts.push_back(t);++cells;}
  }
  Snapshot s;std::array<unsigned,5> leader{};std::array<double,5> value;value.fill(-1);
  for(unsigned j=0;j<cat.keys.size();++j)if(active[j]){
   auto k=cat.keys[j].k;auto h=b3::histogram(cache[j],n);double q=b3::mean(h);
   if(q>value[k.first]||(q==value[k.first]&&k<s.chosen[k.first])){leader[k.first]=j;value[k.first]=q;s.chosen[k.first]=k;s.dist[k.first]=h;}
  }
  for(double q:value)check(q>=0,"empty denomination");
  if(prune&&pairs)for(unsigned j=0;j<cat.keys.size();++j)if(active[j]){
   unsigned k=leader[cat.keys[j].k.first];if(k==j)continue;
   double l=lower_difference(k,j,n);
   if(l>0){active[j]=false;removals.push_back({look,cat.keys[j].k,cat.keys[k].k,l});}
  }
  uint64_t total=0;for(auto& x:cache)total+=x.size();
  check(total==cells&&dd<=cells&&cells<=cat.keys.size()*n,"cumulative census");
  s.cells=cells;s.dd=dd;s.active=std::count(active.begin(),active.end(),true);s.eliminated=cat.keys.size()-s.active;
  check(s.active>=5,"pruned whole denomination");auto met=solver_metrics();s.solves=met.solves;s.hits=met.hits;return s;
 }
};
using Trajectory=std::array<Snapshot,looks.size()>;
Trajectory measure(Search& s,bool prune){
 reset_solver_metrics(true);auto start=std::chrono::steady_clock::now();Trajectory t;
 for(unsigned l=0;l<looks.size();++l){t[l]=s.advance(l,prune);t[l].ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();}
 return t;
}
void run(const b3::Table& table,const Item& it){
 View v{it.twelve,auction(it)};auto start=std::chrono::steady_clock::now();auto cat=candidates(table,v,seed4(it.id,1));
 double rankms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 Search full(v,cat,seed4(it.id,2)),pruned(v,cat,seed4(it.id,2));Trajectory a,b;
 // Alternate timing order across states. Root cache reset per arm;
 // other shared solver caches may remain warm.
 if(it.id%2){b=measure(pruned,true);a=measure(full,false);}else{a=measure(full,false);b=measure(pruned,true);}
 for(unsigned j=0;j<cat.keys.size();++j){auto& x=full.samples()[j];auto& y=pruned.samples()[j];check(x.size()==looks.back()&&y.size()<=x.size()&&std::equal(y.begin(),y.end(),x.begin()),"paired samples changed");}
 for(unsigned l=0;l<looks.size();++l)check(a[l].cells==cat.keys.size()*looks[l]&&b[l].cells<=a[l].cells,"budget");
 if(pruned.removals.empty())for(unsigned l=0;l<looks.size();++l)check(a[l].chosen==b[l].chosen&&a[l].dist==b[l].dist&&a[l].dd==b[l].dd,"no-prune equivalence");
 // Freeze all fit choices before independent holdout; no financial calls.
 c::ContractOrderView z{v.twelve,v.auction,c::Convention::Sochi};reset_solver_metrics(true);Batch hold(z,H,seed4(it.id,3));
 std::map<Key,Dist> truth;for(auto q:cat.keys)truth[q.k]=b3::histogram(hold.get(q.k),H);
 std::cout<<"B4_HAND id="<<it.id<<" cohort="<<(it.id>=uniform)<<" own="<<it.own<<" twelve="<<it.twelve<<" keys="<<cat.keys.size()<<" rank_ms="<<rankms<<" hold_dd="<<hold.requests<<"\n";
 for(unsigned l=0;l<looks.size();++l)for(int p=0;p<2;++p){
  auto s=p?b[l]:a[l];std::cout<<"B4_COST id="<<it.id<<" look="<<l<<" policy="<<p<<" worlds="<<looks[l]<<" dd="<<s.dd<<" cells="<<s.cells<<" solves="<<s.solves<<" hits="<<s.hits<<" active="<<s.active<<" eliminated="<<s.eliminated<<" ms="<<s.ms<<"\n";
  for(int m=0;m<5;++m){
   double best=-1;for(auto q:cat.keys)if(q.k.first==m)best=std::max(best,b3::mean(truth.at(q.k)));
   auto k=s.chosen[m];auto h=s.dist[m],q=truth.at(k);double actual=b3::mean(q);
   double tailmae=0,tailmax=0;for(int t=6;t<=10;++t){double d=std::abs(b3::tail(h,t)-b3::tail(q,t));tailmae+=d/5;tailmax=std::max(tailmax,d);}
   std::cout<<"B4_CASE id="<<it.id<<" look="<<l<<" policy="<<p<<" mode="<<m<<" gain="<<actual-b3::mean(truth.at(cat.legacy[m]))<<" regret="<<best-actual<<" mean_error="<<std::abs(b3::mean(h)-actual)<<" rps="<<b3::rps(h,q)<<" tail_mae="<<tailmae<<" tail_max="<<tailmax<<" changed="<<(k!=a[0].chosen[m])<<" delta_full="<<actual-b3::mean(truth.at(a[l].chosen[m]))<<"\n";
  }
 }
 for(auto r:pruned.removals)std::cout<<"B4_REMOVE id="<<it.id<<" look="<<r.look<<" mode="<<r.loser.first<<" bound="<<r.bound<<" hold_diff="<<b3::mean(truth.at(r.witness))-b3::mean(truth.at(r.loser))<<"\n";
 // Actor-local projection: distinct concealed partitions, same known
 // twelve cards, auction and random stream. Repeat the first checkpoint.
 auto hidden=worlds(v.twelve,2,seed4(it.id,4));if(hidden[0]==hidden[1])hidden[1]=~v.twelve&~hidden[0];
 check(hidden[0]!=hidden[1],"distinct concealed allocation");
 auto project=[&](Mask h){std::array<Mask,3> hands{v.twelve,h,~v.twelve&~h};return View{hands[0],v.auction};};
 for(auto h:hidden){auto x=project(h);auto c=candidates(table,x,seed4(it.id,1));check(c.keys.size()==cat.keys.size(),"candidate substitution size");
  for(unsigned j=0;j<c.keys.size();++j)check(c.keys[j].k==cat.keys[j].k&&c.keys[j].lower==cat.keys[j].lower,"candidate substitution");
  Search s(x,c,seed4(it.id,2));auto q=s.advance(0,true);check(q.chosen==a[0].chosen&&q.dist==a[0].dist&&q.dd==a[0].dd,"selector substitution");}
 std::cout<<"B4_AUDIT id="<<it.id<<" swaps=1 paired=1\n";
}
}

// B5: balanced capacity strata vs IID, uncertainty and prospective difficulty.
// B4 frozen harness copied for research reproducibility; no production changes.
namespace b5 {
using namespace a3d;
using b4::View;using b4::Catalogue;
constexpr std::array<unsigned,5> looks{4,8,16,32,64};
constexpr unsigned H=128, strata=4;
constexpr double alpha=.03;
uint64_t seed5(unsigned id,unsigned purpose){return 202612170000000ULL+uint64_t(id)*10000ULL+purpose;}
std::vector<Item> panel5(){
 std::set<Mask> used,tw;
 for(const auto& it:panel()){used.insert(it.own);tw.insert(it.twelve);}
 for(const auto& it:b4::panel4()){used.insert(it.own);tw.insert(it.twelve);}
 std::mt19937_64 rng(202612170100000ULL);std::vector<Item> out;
 for(unsigned i=0;i<N;++i){
  int first=i%3,floor=((i/3)%2)*5;bool border=i>=uniform;
  for(unsigned t=0;;++t){
   check(t<100000,"panel cap");Mask own=misere_selection::candidate(rng);if(used.contains(own))continue;
   if(border&&(margin(own,floor)!=((i/6)%2?-1:0)||misere_selection::rank_gaps(own,~own)<=11))continue;
   std::vector<int> rest;for(Mask m=~own;m;m&=m-1)rest.push_back(std::countr_zero(m));std::shuffle(rest.begin(),rest.end(),rng);
   Mask twelve=own|bit(rest[0])|bit(rest[1]);if(tw.contains(twelve))continue;
   used.insert(own);tw.insert(twelve);out.push_back({i,own,twelve,first,floor});break;
  }
 }return out;
}
// Exact rank/unrank of fixed-capacity subsets. Lexicographic ordering of
// included card indices, deterministic and independent of concealed reality.
Mask unrank(Mask pool,int k,uint64_t rank){
 check(rank<binom(std::popcount(pool),k),"subset rank");Mask out=0;
 while(k){
  check(pool!=0,"unrank pool");int c=std::countr_zero(pool);pool&=pool-1;
  auto n=binom(std::popcount(pool),k-1);
  if(rank<n){out|=bit(c);--k;}else rank-=n;
 }
 check(rank==0,"subset rank remainder");return out;
}
struct Partition{
 Mask twelve,inside,outside;int suit;unsigned u;
 uint64_t count=0;
 explicit Partition(Mask t):twelve(t),inside(0),outside(0),suit(0),u(0){
  // Choose the longest known suit: public, deterministic proxy for likely
  // trump. Break ties by normal suit index. No future candidate/payoff input.
  for(int s=1;s<4;++s)if(std::popcount(twelve&(Mask(255)<<(8*s)))>std::popcount(twelve&(Mask(255)<<(8*suit))))suit=s;
  inside=(~twelve)&(Mask(255)<<(8*suit));outside=(~twelve)&~inside;u=std::popcount(inside);
  for(unsigned k=0;k<=u;++k)count+=binom(u,k)*binom(20-u,10-k);
  check(count==binom(20,10)&&count%strata==0,"stratification census");
 }
 Mask at(uint64_t r)const{
  check(r<count,"world rank");
  for(unsigned k=0;k<=u;++k){
   auto a=binom(u,k),b=binom(20-u,10-k),n=a*b;
   if(r<n){auto x=unrank(inside,k,r/b)|unrank(outside,10-k,r%b);check(!(x&twelve)&&std::popcount(x)==10,"world allocation");return x;}
   r-=n;
  }
  throw std::runtime_error("world unrank");
 }
 std::vector<Mask> draw(uint64_t seed,bool balanced)const{
  std::mt19937_64 rng(seed);std::vector<Mask> out;uint64_t width=count/strata;
  for(unsigned i=0;i<looks.back();++i){
   // Each four-draw block contains one independent uniform rank per equal
   // stratum. Every reported prefix is balanced. No adaptive stratum choice.
   uint64_t lo=balanced?(i%strata)*width:0,hi=balanced?lo+width-1:count-1;
   std::uniform_int_distribution<uint64_t> d(lo,hi);out.push_back(at(d(rng)));
  }
  return out;
 }
};
struct Interval{double lo=0,hi=1;};
Interval band(double p,double lo,double hi,double e){
 return {std::max(lo,p-e),std::min(hi,p+e)};
}
struct Result{
 std::array<Key,5> chosen{};
 std::array<Dist,5> dist{};
 std::vector<Dist> all;
 std::vector<Interval> means;
 std::vector<std::array<Interval,5>> tails;
 std::array<double,5> gap{},paired_sd{},risk{},regret_bound{};
 uint64_t dd=0,cells=0,solves=0,hits=0;double ms=0;
};
class Search{
 View v;Catalogue cat;std::vector<Mask> draws;
 std::vector<std::vector<int>> cache;uint64_t dd=0,cells=0;
public:
 Search(View x,Catalogue k,std::vector<Mask> w):v(x),cat(std::move(k)),draws(std::move(w)),cache(cat.keys.size()){
  check(draws.size()==looks.back(),"fit world cap");
 }
 const auto& samples()const{return cache;}
 Result advance(unsigned look){
  unsigned n=looks.at(look);
  for(unsigned j=0;j<cat.keys.size();++j){
   auto q=cat.keys[j];auto& ts=cache[j];Position p;
   p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=q.k.first;p.hand[p.declarer]=v.twelve&~q.k.second;
   while(ts.size()<n){int t=10;if(q.lower!=10){auto h=draws[ts.size()];p.hand[(p.declarer+1)%3]=h;p.hand[(p.declarer+2)%3]=~v.twelve&~h;validate(p);t=optimized(p);++dd;}
    check(t>=q.lower&&t<=10,"cash certificate");ts.push_back(t);++cells;}
  }
  Result r;auto K=cat.keys.size();r.all.resize(K);r.means.resize(K);r.tails.resize(K);
  // Joint, two-sided bounded-variable Hoeffding over BOTH arms, all
  // candidates, 5 tail probabilities + mean and every prescribed look.
  // Balanced arm has independent but nonidentical draws; balanced
  // stratum weights make its arithmetic mean unbiased at each look.
  double e=std::sqrt(std::log(2.*2*K*6*looks.size()/alpha)/(2.*n));
  std::array<int,5> winner{},runner{};winner.fill(-1);runner.fill(-1);
  auto better=[&](int a,int b){if(b<0)return true;double x=b3::mean(r.all[a]),y=b3::mean(r.all[b]);return x>y||(x==y&&cat.keys[a].k<cat.keys[b].k);};
  for(unsigned j=0;j<K;++j){
   auto q=cat.keys[j];auto h=b3::histogram(cache[j],n);r.all[j]=h;double mu=b3::mean(h);
   r.means[j]=band(mu,q.lower,10,(10-q.lower)*e);
   for(int t=6;t<=10;++t){double p=b3::tail(h,t);r.tails[j][t-6]=t<=q.lower?Interval{1,1}:band(p,0,1,e);}
   int m=q.k.first;if(better(j,winner[m])){runner[m]=winner[m];winner[m]=j;}else if(better(j,runner[m]))runner[m]=j;
  }
  for(int m=0;m<5;++m){
   int j=winner[m],k=runner[m];check(j>=0,"missing denomination");
   r.chosen[m]=cat.keys[j].k;r.dist[m]=r.all[j];
   double hi=r.means[j].hi;for(unsigned i=0;i<K;++i)if(cat.keys[i].k.first==m)hi=std::max(hi,r.means[i].hi);
   r.regret_bound[m]=std::max(0.,hi-r.means[j].lo);
   // All features defined before holdout. Gap/SD compare leading two
   // candidates on common worlds; if no alternative, gap and SD are zero.
   if(k>=0){double d=0,sq=0;for(unsigned i=0;i<n;++i){double z=cache[j][i]-cache[k][i];d+=z;sq+=z*z;}
    r.gap[m]=d/n;r.paired_sd[m]=std::sqrt(std::max(0.,(sq-d*d/n)/(n-1)));}
   // Largest empirical Bernoulli variance among legal contract thresholds.
   for(int t=6;t<=10;++t){double p=b3::tail(r.dist[m],t);r.risk[m]=std::max(r.risk[m],p*(1-p));}
  }
  r.dd=dd;r.cells=cells;auto met=solver_metrics();r.solves=met.solves;r.hits=met.hits;
  check(cells==K*n&&dd<=cells,"cumulative census");return r;
 }
};
using Trajectory=std::array<Result,looks.size()>;
Trajectory measure(Search& s){
 reset_solver_metrics(true);auto start=std::chrono::steady_clock::now();Trajectory t;
 for(unsigned l=0;l<looks.size();++l){t[l]=s.advance(l);t[l].ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();}
 return t;
}
double outside(Interval i,double x){return std::max({0.,i.lo-x,x-i.hi});}
void run(const b3::Table& table,const Item& it){
 View v{it.twelve,auction(it)};auto begin=std::chrono::steady_clock::now();auto cat=b4::candidates(table,v,seed5(it.id,1));Partition part(v.twelve);
 auto w0=part.draw(seed5(it.id,2),false),w1=part.draw(seed5(it.id,2),true);
 double prep=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
 // Exhaustive allocation census on one holding only: verify rank bijection
 // and contiguous count strata, no DD calls; excluded from timing.
 if(it.id==0){std::set<Mask> uniq;unsigned previous=0;
  for(uint64_t r=0;r<part.count;++r){auto h=part.at(r);unsigned k=std::popcount(h&part.inside);check(k>=previous,"stratum ordering");previous=k;uniq.insert(h);}
  check(uniq.size()==part.count,"allocation bijection");}
 Search iid(v,cat,w0),strat(v,cat,w1);std::array<Trajectory,2> f;
 if(it.id%2){f[1]=measure(strat);f[0]=measure(iid);}else{f[0]=measure(iid);f[1]=measure(strat);}
 c::ContractOrderView z{v.twelve,v.auction,c::Convention::Sochi};
 reset_solver_metrics(true);Batch hold(z,H,seed5(it.id,3));std::map<Key,Dist> truth;
 for(auto q:cat.keys)truth[q.k]=b3::histogram(hold.get(q.k),H);
 std::cout<<"B5_HAND id="<<it.id<<" cohort="<<(it.id>=uniform)<<" own="<<it.own<<" twelve="<<it.twelve<<" keys="<<cat.keys.size()<<" suit="<<part.suit<<" unknown="<<part.u<<" prep_ms="<<prep<<" hold_dd="<<hold.requests<<"\n";
 for(unsigned a=0;a<2;++a)for(unsigned l=0;l<looks.size();++l){
  const auto& s=f[a][l];unsigned n=looks[l];
  std::cout<<"B5_COST id="<<it.id<<" arm="<<a<<" look="<<l<<" worlds="<<n<<" dd="<<s.dd<<" solves="<<s.solves<<" hits="<<s.hits<<" ms="<<s.ms<<"\n";
  double allmae=0,allrps=0,alltail=0;
  for(unsigned j=0;j<cat.keys.size();++j){auto q=truth.at(cat.keys[j].k);allmae+=std::abs(b3::mean(s.all[j])-b3::mean(q));allrps+=b3::rps(s.all[j],q);
   for(int t=6;t<=10;++t)alltail+=std::abs(b3::tail(s.all[j],t)-b3::tail(q,t))/5;}
  std::cout<<"B5_ALL id="<<it.id<<" arm="<<a<<" look="<<l<<" mae="<<allmae/cat.keys.size()<<" rps="<<allrps/cat.keys.size()<<" tail="<<alltail/cat.keys.size()<<"\n";
  for(int m=0;m<5;++m){
   auto key=s.chosen[m];unsigned j=0;while(j<cat.keys.size()&&cat.keys[j].k!=key)++j;check(j<cat.keys.size(),"selected key");
   const auto& q=truth.at(key);double actual=b3::mean(q),best=0;
   for(auto k:cat.keys)if(k.k.first==m)best=std::max(best,b3::mean(truth.at(k.k)));
   double tail=0,tailmax=0,width=0,out=0;unsigned extremes=0,noncert=0;
   for(int t=6;t<=10;++t){double p=b3::tail(s.dist[m],t),target=b3::tail(q,t),d=std::abs(p-target);auto b=s.tails[j][t-6];
    tail+=d/5;tailmax=std::max(tailmax,d);width+=(b.hi-b.lo)/5;out=std::max(out,outside(b,target));extremes+=p==0||p==1;noncert+=(p==0||p==1)&&b.hi>b.lo;}
   double final_actual=b3::mean(truth.at(f[a].back().chosen[m]));
   auto finalq=truth.at(f[a].back().chosen[m]);double finaltail=0;for(int t=6;t<=10;++t)finaltail+=std::abs(b3::tail(f[a].back().dist[m],t)-b3::tail(finalq,t))/5;
   std::cout<<"B5_CASE id="<<it.id<<" arm="<<a<<" look="<<l<<" mode="<<m<<" gain="<<actual-b3::mean(truth.at(cat.legacy[m]))<<" regret="<<best-actual<<" mae="<<std::abs(b3::mean(s.dist[m])-actual)<<" rps="<<b3::rps(s.dist[m],q)<<" tail="<<tail<<" tailmax="<<tailmax<<" width="<<width<<" outside="<<out<<" meanwidth="<<s.means[j].hi-s.means[j].lo<<" meanoutside="<<outside(s.means[j],actual)<<" bound="<<s.regret_bound[m]<<" extremes="<<extremes<<" noncert="<<noncert<<" gap="<<s.gap[m]<<" sd="<<s.paired_sd[m]<<" risk="<<s.risk[m]<<" future="<<final_actual-actual<<" tailbenefit="<<tail-finaltail<<"\n";
  }
 }
 // Independently project alternative actual concealed partitions; same
 // public input and seed must yield identical ranked keys and both samples.
 auto hidden=worlds(v.twelve,2,seed5(it.id,4));if(hidden[0]==hidden[1])hidden[1]=~v.twelve&~hidden[0];
 check(hidden[0]!=hidden[1],"distinct concealed allocation");
 auto project=[&](Mask h){std::array<Mask,3> hands{v.twelve,h,~v.twelve&~h};return View{hands[0],v.auction};};
 for(auto h:hidden){auto x=project(h);auto c=b4::candidates(table,x,seed5(it.id,1));check(c.keys.size()==cat.keys.size(),"candidate substitution size");
  for(unsigned j=0;j<c.keys.size();++j)check(c.keys[j].k==cat.keys[j].k&&c.keys[j].lower==cat.keys[j].lower,"candidate substitution");
  Partition p(x.twelve);for(unsigned a=0;a<2;++a){auto draws=p.draw(seed5(it.id,2),a);check(draws==(a?w1:w0),"sampler substitution");Search s(x,c,draws);auto r=s.advance(0);check(r.chosen==f[a][0].chosen&&r.all==f[a][0].all&&r.dd==f[a][0].dd,"selector substitution");}}
 std::cout<<"B5_AUDIT id="<<it.id<<" swaps=1 census="<<(it.id==0)<<"\n";
}
}

// B6 final pre-integration gate: fixed questions, fixed cell budgets.
namespace b6 {
using namespace a3d;
using b4::View;using b4::Catalogue;
constexpr unsigned pilot=8,H=128;
constexpr std::array<unsigned,2> increments{4,8};
constexpr double alpha=.03;
uint64_t seed6(unsigned id,unsigned purpose){return 202612180000000ULL+uint64_t(id)*10000ULL+purpose;}
std::vector<Item> panel6(){
 std::set<Mask> used,tw;
 for(auto xs:{panel(),b4::panel4(),b5::panel5()})for(auto it:xs){used.insert(it.own);tw.insert(it.twelve);}
 std::mt19937_64 rng(202612180100000ULL);std::vector<Item> out;
 for(unsigned i=0;i<N;++i){
  int first=i%3,floor=((i/3)%2)*5;bool border=i>=uniform;
  for(unsigned t=0;;++t){
   check(t<100000,"panel cap");Mask own=misere_selection::candidate(rng);if(used.contains(own))continue;
   if(border&&(margin(own,floor)!=((i/6)%2?-1:0)||misere_selection::rank_gaps(own,~own)<=11))continue;
   std::vector<int> rest;for(Mask m=~own;m;m&=m-1)rest.push_back(std::countr_zero(m));std::shuffle(rest.begin(),rest.end(),rng);
   Mask twelve=own|bit(rest[0])|bit(rest[1]);if(tw.contains(twelve))continue;
   used.insert(own);tw.insert(twelve);out.push_back({i,own,twelve,first,floor});break;
  }
 }return out;
}
// Exact-binomial interval by inversion of binomial tails. Independent
// post-pilot IID draws only; conditional on the frozen question.
long double cdf(unsigned n,unsigned k,long double p){
 if(k>=n||p==0)return 1;if(p==1)return 0;
 long double q=1-p,term=std::pow(q,n),s=term;
 for(unsigned i=0;i<k;++i){term*=static_cast<long double>(n-i)/(i+1)*p/q;s+=term;}
 return std::min(1.L,std::max(0.L,s));
}
struct Interval{double lo,hi;};
Interval cp(unsigned n,unsigned k,double error){
 check(n&&k<=n&&error>0&&error<1,"binomial arguments");
 long double a=error/2,lo=0,hi=1;
 // Symmetry: lower endpoint solves P_{p}(X>=k)=a; upper
 // solves P_p(X<=k)=a. CDF evaluated with long double.
 auto upper=[&](unsigned x){
  if(x==n)return 1.L;
  long double l=0,h=1;
  for(int j=0;j<80;++j){auto mid=(l+h)/2;if(cdf(n,x,mid)>a)l=mid;else h=mid;}
  return h; // outward conservative numerical rounding
 };
 if(k)lo=1-upper(n-k);
 if(k<n)hi=upper(k);
 return {std::max(0.,std::nextafter(double(lo),0.)),std::min(1.,std::nextafter(double(hi),1.))};
}
void interval_tests(){
 for(unsigned n:{1u,4u,8u,16u,64u,240u}){
  auto z=cp(n,0,.03/4),o=cp(n,n,.03/4);
  double e=1-std::pow(.03/8,1./n);
  check(z.lo==0&&o.hi==1&&std::abs(z.hi-e)<1e-10&&std::abs(o.lo-(1-e))<1e-10,"exact endpoint");
  double prevlo=0,prevhi=0;
  for(unsigned k=0;k<=n;++k){auto b=cp(n,k,.03/4);check(b.lo<=double(k)/n&&b.hi>=double(k)/n&&b.lo+1e-12>=prevlo&&b.hi+1e-12>=prevhi,"interval monotonicity");prevlo=b.lo;prevhi=b.hi;}
 }
}
struct Question{unsigned fixed;int mode,threshold;std::vector<unsigned> group;};
struct Search{
 View v;Catalogue cat;std::vector<Mask> draws;std::vector<std::vector<int>> cache;uint64_t dd=0,cells=0;
 Search(View x,Catalogue k,std::vector<Mask> w):v(x),cat(std::move(k)),draws(std::move(w)),cache(cat.keys.size()){}
 void advance(unsigned j,unsigned n){
  check(j<cat.keys.size()&&n<=draws.size()&&n>=cache[j].size(),"sample budget");
  auto q=cat.keys[j];auto& ts=cache[j];Position p;p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=q.k.first;p.hand[p.declarer]=v.twelve&~q.k.second;
  while(ts.size()<n){int t=10;if(q.lower!=10){auto h=draws[ts.size()];p.hand[(p.declarer+1)%3]=h;p.hand[(p.declarer+2)%3]=~v.twelve&~h;validate(p);t=optimized(p);++dd;}
   check(t>=q.lower&&t<=10,"cash certificate");ts.push_back(t);++cells;}
 }
 double mu(unsigned j,unsigned n)const{check(n&&cache[j].size()>=n,"mean prefix");return b3::mean(b3::histogram(cache[j],n));}
 unsigned best(const std::vector<unsigned>& js,unsigned n)const{
  check(!js.empty(),"empty choice");unsigned a=js.front();
  for(auto j:js){auto x=mu(j,n),y=mu(a,n);if(x>y||(x==y&&cat.keys[j].k<cat.keys[a].k))a=j;}return a;
 }
 Question question()const{
  std::vector<unsigned> js;for(unsigned j=0;j<cat.keys.size();++j)js.push_back(j);
  unsigned a=best(js,pilot);int m=cat.keys[a].k.first;Question q{a,m,7,{}};
  for(unsigned j=0;j<cat.keys.size();++j)if(cat.keys[j].k.first==m)q.group.push_back(j);
  // Simulated player selects highest pilot mean, requests seven tricks.
  // Synthetic auction floors six/seven make every mode at seven legal.
  check(!q.group.empty(),"question group");return q;
 }
};
struct Snap{
 unsigned chosen,n,prob_n,success;double prob,mean,ms;Interval band;uint64_t dd,cells,solves,hits;
};
using Traj=std::array<Snap,increments.size()>;
Traj measure(Search& s,const Question& q,int policy){
 // Pilot copied into every arm. Counters below count incremental work.
 uint64_t base_dd=s.dd,base_cells=s.cells;unsigned K=s.cat.keys.size(),M=q.group.size();
 reset_solver_metrics(true);auto start=std::chrono::steady_clock::now();Traj out;
 for(unsigned l=0;l<increments.size();++l){
  unsigned b=increments[l],budget=b*K,common=pilot+b;
  if(policy==0){for(unsigned j=0;j<K;++j)s.advance(j,common);}
  else if(policy==1)s.advance(q.fixed,pilot+budget);
  else{
   common=pilot+budget/M;unsigned extra=budget%M;
   // Spend remainder on the first keys in frozen order, but use the
   // equal common prefix for comparison. Residual cells are retained.
   for(unsigned j=0;j<M;++j)s.advance(q.group[j],common+(j<extra));
  }
  check(s.cells-base_cells==budget,"matched cell budget");
  unsigned chosen=policy==1?q.fixed:s.best(q.group,common);
  auto& v=s.cache[q.fixed];unsigned n=v.size()-pilot,k=0;check(n>0,"fresh probability samples");
  for(unsigned j=pilot;j<v.size();++j)k+=v[j]>=q.threshold;
  // Probability arm vs uniform, two fixed looks => four intervals.
  // Choice arm's probability interval is not used as a claim.
  auto ci=q.threshold<=s.cat.keys[q.fixed].lower?Interval{1,1}:cp(n,k,alpha/4);
  auto met=solver_metrics();out[l]={chosen,policy==1?unsigned(s.cache[chosen].size()):common,n,k,double(k)/n,s.mu(chosen,policy==1?s.cache[chosen].size():common),std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count(),ci,s.dd-base_dd,s.cells-base_cells,met.solves,met.hits};
 }
 return out;
}
void run(const b3::Table& table,const Item& it){
 View v{it.twelve,auction(it)};auto start=std::chrono::steady_clock::now();auto cat=b4::candidates(table,v,seed6(it.id,1));
 unsigned K=cat.keys.size();auto ws=worlds(v.twelve,pilot+increments.back()*K,seed6(it.id,2));Search base(v,cat,ws);
 reset_solver_metrics(true);for(unsigned j=0;j<K;++j)base.advance(j,pilot);auto q=base.question();
 double pilot_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 std::array<Search,3> arms{base,base,base};std::array<Traj,3> f;
 // Rotate arm execution order; shared pilot, root cache reset for each.
 for(int i=0;i<3;++i){int a=(i+it.id)%3;f[a]=measure(arms[a],q,a);}
 for(unsigned j=0;j<K;++j)for(int a=1;a<3;++a){auto& x=arms[0].cache[j];auto& y=arms[a].cache[j];check(std::equal(x.begin(),x.begin()+std::min(x.size(),y.size()),y.begin()),"shared prefix");}
 c::ContractOrderView z{v.twelve,v.auction,c::Convention::Sochi};reset_solver_metrics(true);Batch hold(z,H,seed6(it.id,3));
 std::map<unsigned,Dist> truth;for(auto j:q.group)truth[j]=b3::histogram(hold.get(cat.keys[j].k),H);
 double p=b3::tail(truth.at(q.fixed),q.threshold),best=0;
 for(auto j:q.group)best=std::max(best,b3::mean(truth.at(j)));
 double base_regret=best-b3::mean(truth.at(q.fixed)),base_p=b3::tail(b3::histogram(base.cache[q.fixed],pilot),q.threshold);
 std::cout<<"B6_HAND id="<<it.id<<" cohort="<<(it.id>=uniform)<<" own="<<it.own<<" twelve="<<it.twelve<<" keys="<<K<<" group="<<q.group.size()<<" mode="<<q.mode<<" pilot_dd="<<base.dd<<" pilot_ms="<<pilot_ms<<" hold_dd="<<hold.requests<<" pilot_regret="<<base_regret<<" pilot_error="<<std::abs(base_p-p)<<" pilot_risk="<<base_p*(1-base_p)<<" truth="<<p<<"\n";
 for(unsigned l=0;l<increments.size();++l)for(int a=0;a<3;++a){
  auto s=f[a][l];double regret=best-b3::mean(truth.at(s.chosen));
  std::cout<<"B6_CASE id="<<it.id<<" look="<<l<<" arm="<<a<<" cells="<<s.cells<<" dd="<<s.dd<<" solves="<<s.solves<<" hits="<<s.hits<<" ms="<<s.ms<<" choice_n="<<s.n<<" prob_n="<<s.prob_n<<" success="<<s.success<<" error="<<std::abs(s.prob-p)<<" brier="<<p*(1-s.prob)*(1-s.prob)+(1-p)*s.prob*s.prob<<" width="<<s.band.hi-s.band.lo<<" outside="<<std::max({0.,s.band.lo-p,p-s.band.hi})<<" regret="<<regret<<" changed="<<(s.chosen!=q.fixed)<<" extreme="<<(s.success==0||s.success==s.prob_n)<<" uncert_extreme="<<((s.success==0||s.success==s.prob_n)&&s.band.hi>s.band.lo)<<"\n";
 }
 // Same public projection, independent concealed reality. Recreate
 // pilot and frozen question with identical random stream.
 auto hidden=worlds(v.twelve,2,seed6(it.id,4));if(hidden[0]==hidden[1])hidden[1]=~v.twelve&~hidden[0];
 check(hidden[0]!=hidden[1],"distinct concealed allocation");
 for(auto h:hidden){std::array<Mask,3> hands{v.twelve,h,~v.twelve&~h};View x{hands[0],v.auction};auto c=b4::candidates(table,x,seed6(it.id,1));check(c.keys.size()==K,"substitution keys");
  Search s(x,c,worlds(x.twelve,pilot+increments.back()*K,seed6(it.id,2)));
  for(unsigned j=0;j<K;++j){check(c.keys[j].k==cat.keys[j].k&&c.keys[j].lower==cat.keys[j].lower,"substitution catalogue");s.advance(j,pilot);}
  auto y=s.question();check(s.cache==base.cache&&y.fixed==q.fixed&&y.mode==q.mode&&y.group==q.group,"substitution question");}
 std::cout<<"B6_AUDIT id="<<it.id<<" swaps=1 paired=1\n";
}
}
int main(int argc,char** argv){
 check(argc==2,"shard");unsigned s=std::stoul(argv[1]);check(s<a3d::shards,"shard");std::cout<<std::setprecision(12);
 b6::interval_tests();b3::Table table;for(auto& it:b6::panel6())if(it.id%a3d::shards==s)b6::run(table,it);std::cout<<"B6_PASS\n";
}
