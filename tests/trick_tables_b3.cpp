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
uint64_t newseed(unsigned id,unsigned p){return 202612150000000ULL+uint64_t(id)*10000ULL+p;}
void run(const Table& table,const Item& it){
 auto a=auction(it);c::ContractOrderView v{it.twelve,a,c::Convention::Sochi};int lead=a.first==a.owner;
 // 2x2 ablation: same isolated-suit solver, same convolution; only
 // allocation weighting and exhaustive vs restricted candidate generation vary.
 std::array<Choice,4> cs;
 for(int j=0;j<4;++j)cs[j]=all_discards(table,v.twelve,lead,j%2,j>=2);
 auto r=rank(v,newseed(it.id,1));std::vector<Key> keys;auto add=[&](Key k){if(std::find(keys.begin(),keys.end(),k)==keys.end())keys.push_back(k);};
 std::array<std::array<Key,5>,6> choices{};
 for(int m=0;m<5;++m){
  choices[0][m]=r.legacy[m];add(choices[0][m]);
  for(int j=0;j<4;++j){choices[j+1][m]={m,c::canonical_discard(v.twelve,cs[j].discard)};add(choices[j+1][m]);}
  auto i=std::find_if(r.strength.begin(),r.strength.end(),[&](Key k){return k.first==m&&k!=r.legacy[m];});
  choices[5][m]=i==r.strength.end()?r.legacy[m]:*i;add(choices[5][m]);
 }
 // Freeze union before drawing. Trick-only DD selection, shared worlds,
 // no financial utility or settlement in ranking/refinement.
 reset_solver_metrics(true);auto start=std::chrono::steady_clock::now();Batch fit(v,32,newseed(it.id,2));
 for(auto k:keys)fit.get(k);
 double fitms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 reset_solver_metrics(true);Batch hold(v,128,newseed(it.id,3));
 std::map<Key,Dist> truth;for(auto k:keys)truth[k]=histogram(hold.get(k),128);
 std::cout<<"B3_HAND id="<<it.id<<" cohort="<<(it.id>=uniform)<<" own="<<it.own<<" twelve="<<it.twelve<<" keys="<<keys.size()<<" fit_dd="<<fit.requests<<" fit_ms="<<fitms<<" hold_dd="<<hold.requests<<"\n";
 for(int j=0;j<4;++j)std::cout<<"B3_ANALYTIC id="<<it.id<<" model="<<j<<" candidates="<<cs[j].n<<" ms="<<cs[j].ms<<" discard="<<cs[j].discard<<" score="<<cs[j].score<<"\n";
 for(int m=0;m<5;++m){
  double best=-1;for(auto k:keys)if(k.first==m)best=std::max(best,mean(truth.at(k)));
  double base=mean(truth.at(choices[0][m]));
  for(int j=0;j<8;++j){Key k=choices[0][m];
   if(j<6)k=choices[j][m];
   else{unsigned n=j==6?8:32;double val=-1;for(auto q:keys)if(q.first==m){double x=mean(histogram(fit.get(q),n));if(x>val||(x==val&&q<k)){val=x;k=q;}}}
   auto q=truth.at(k);auto u=distribution(table,v.twelve,k.second,lead,0),c=distribution(table,v.twelve,k.second,lead,1);
   std::cout<<"B3_CASE id="<<it.id<<" mode="<<m<<" model="<<j<<" gain="<<mean(q)-base<<" regret="<<best-mean(q)<<" uniform_bias="<<mean(u)-mean(q)<<" capacity_bias="<<mean(c)-mean(q)<<" uniform_rps="<<rps(u,q)<<" capacity_rps="<<rps(c,q)<<"\n";
  }
 }
 // Actor-local input only; independently project alternative concealed
 // allocations and compare analytic rank outputs. No actual-deal access.
 auto hidden=worlds(v.twelve,2,newseed(it.id,4));if(hidden[0]==hidden[1])hidden[1]=~v.twelve&~hidden[0];
 auto project=[&](Mask h){std::array<Mask,3> cards{v.twelve,h,~v.twelve&~h};return cards[0];};
 auto x=all_discards(table,project(hidden[0]),lead,1,true),y=all_discards(table,project(hidden[1]),lead,1,true);
 check(hidden[0]!=hidden[1]&&x.discard==y.discard&&x.score==y.score&&x.discard==cs[3].discard,"hidden invariance");
 std::cout<<"B3_AUDIT id="<<it.id<<" swaps=1\n";
}
}
int main(int argc,char** argv){
 check(argc==2,"shard");unsigned s=std::stoul(argv[1]);check(s<a3d::shards,"shard");
 std::cout<<std::setprecision(12);auto start=std::chrono::steady_clock::now();b3::Table t;
 std::cout<<"B3_TABLE shard="<<s<<" entries="<<t.size()<<" partitions="<<t.partitions<<" bytes="<<t.bytes()<<" ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<"\n";
 for(auto& it:a3d::panel())if(it.id%a3d::shards==s)b3::run(t,it);
 std::cout<<"B3_PASS\n";
}
