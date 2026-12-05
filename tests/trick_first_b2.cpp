// B2/D1: trick-first, opt-in financial research; no production integration.
#define main frozen_a3d_main
#include "auction_a3d.cpp"
#undef main
namespace b2 {
using namespace a3d;
constexpr unsigned H=128, L=4;
constexpr std::array<unsigned,L> looks{8,32,64,128};
constexpr double alpha=.03; // research confidence level, NOT relative error
uint64_t seed2(unsigned i,unsigned p){return 202612140000000ULL+uint64_t(i)*10000ULL+p;}
std::vector<Item> panel2(){
 std::set<Mask> used,tw;for(auto& i:panel()){used.insert(i.own);tw.insert(i.twelve);}
 std::mt19937_64 rng(202612140100000ULL);std::vector<Item> out;
 for(unsigned i=0;i<N;++i){int first=i%3,floor=((i/3)%2)*5;bool border=i>=uniform;
  for(unsigned t=0;;++t){check(t<100000,"panel cap");Mask own=misere_selection::candidate(rng);if(used.contains(own))continue;
   if(border&&(margin(own,floor)!=((i/6)%2?-1:0)||misere_selection::rank_gaps(own,~own)<=11))continue;
   std::vector<int> rest;for(Mask m=~own;m;m&=m-1)rest.push_back(std::countr_zero(m));std::shuffle(rest.begin(),rest.end(),rng);
   Mask twelve=own|bit(rest[0])|bit(rest[1]);if(tw.contains(twelve))continue;
   used.insert(own);tw.insert(twelve);out.push_back({i,own,twelve,first,floor});break;}
 }return out;
}
// Level I sees only twelve known cards and legal auction. No convention,
// ledger, financial utility or actual concealed allocation in its API.
struct TrickView{Mask twelve;c::Auction auction;};
struct Candidate{Key key;int lower;int strength;};
struct Catalogue{std::vector<Candidate> all;std::vector<Key> early;};
Catalogue catalogue(const TrickView& v,uint64_t seed){
 Catalogue r;std::set<Mask> ds;
 for(Mask a=v.twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)ds.insert(c::canonical_discard(v.twelve,bit(std::countr_zero(a))|bit(std::countr_zero(b))));
 std::array<std::vector<Candidate>,5> groups;
 auto add=[&](Key k){if(std::find(r.early.begin(),r.early.end(),k)==r.early.end())r.early.push_back(k);};
 for(int m=0;m<5;++m){auto ls=levels(v.auction,m);if(ls.empty())continue;
  // The certificate API requires a convention but the certificate itself
  // is a trick bound, independent of financial settlement.
  c::ContractOrderView z{v.twelve,v.auction,c::Convention::Sochi};
  Key legacy=key(v.twelve,{ls.front(),c::discard_bot(v.twelve,ls.front(),seed)});add(legacy);
  for(auto d:ds){Candidate q{{m,d},c::cash_certificate(z,{ls.front(),d}).lower(),c::strength(v.twelve&~d,m)};groups[m].push_back(q);r.all.push_back(q);}
  std::sort(groups[m].begin(),groups[m].end(),[](const Candidate& a,const Candidate& b){if(a.strength!=b.strength)return a.strength>b.strength;if(a.lower!=b.lower)return a.lower>b.lower;return a.key<b.key;});
 }
 // One additional strength-ranked alternative per denomination if distinct.
 for(auto& g:groups)for(auto q:g)if(std::find(r.early.begin(),r.early.end(),q.key)==r.early.end()){add(q.key);break;}
 check(!r.early.empty(),"empty trick catalogue");return r;
}
class TrickSearch{
 TrickView v;Catalogue cat;std::vector<Mask> draws;
 std::map<Key,std::vector<int>> cache;uint64_t dd=0;
public:
 TrickSearch(TrickView x,uint64_t seed):v(x),cat(catalogue(x,seed)),draws(worlds(x.twelve,looks.back(),seed+1)){}
 const TrickView& view()const{return v;}
 const Catalogue& candidates()const{return cat;}
 const std::map<Key,std::vector<int>>& completed()const{return cache;}
 uint64_t requests()const{return dd;}
 void advance(unsigned n){check(n<=draws.size(),"sample cap");
  for(auto k:cat.early){auto& ts=cache[k];auto i=std::find_if(cat.all.begin(),cat.all.end(),[&](const Candidate& a){return a.key==k;});check(i!=cat.all.end(),"unknown key");
   Position p;p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=k.first;p.hand[p.declarer]=v.twelve&~k.second;
   while(ts.size()<n){int t=10;if(i->lower!=10){auto h=draws[ts.size()];p.hand[(p.declarer+1)%3]=h;p.hand[(p.declarer+2)%3]=~v.twelve&~h;validate(p);t=optimized(p);++dd;}
    check(t>=i->lower&&t<=10,"cash certificate");ts.push_back(t);}
  }
 }
};
Dist hist(const std::vector<int>& ts,unsigned n){check(n&&n<=ts.size(),"hist n");Dist h{};for(unsigned i=0;i<n;++i)h[ts[i]]+=1./n;return h;}
double mean(const Dist& h){double x=0;for(int t=0;t<=10;++t)x+=t*h[t];return x;}
double tail(const Dist& h,int t){return std::accumulate(h.begin()+t,h.end(),0.);}
struct Bounds{double lo,hi,estimate;bool sampled;};
struct Certificate{c::ContractOrder chosen;double regret,restricted_regret,estimate;unsigned orders,unseen;};
// Level II is deliberately separate. Simultaneous fixed-checkpoint
// Hoeffding intervals, union bound over all legal orders, conventions,
// and the four predetermined sample counts. No arbitrary-time guarantee
// between checkpoints. Deterministic support bounds cover unsampled keys.
Certificate finance(const TrickSearch& s,c::Convention cv,unsigned n){
 const auto& v=s.view();auto& cat=s.candidates();auto& cache=s.completed();
 unsigned M=0;for(auto q:cat.all)M+=levels(v.auction,q.key.first).size();
 double best=-1e100,chosenlo=0,allhi=-1e100,seenhi=-1e100;Certificate r{};r.orders=M;
 for(auto q:cat.all)for(int b:levels(v.auction,q.key.first)){
  double lo=1e100,hi=-1e100;for(int t=q.lower;t<=10;++t){double u=c::single_whist_score3(b,t,cv)/3.;lo=std::min(lo,u);hi=std::max(hi,u);}
  Bounds z{lo,hi,0,false};auto i=cache.find(q.key);
  if(i!=cache.end()&&i->second.size()>=n){
   z.sampled=true;for(unsigned j=0;j<n;++j)z.estimate+=c::single_whist_score3(b,i->second[j],cv)/3.;z.estimate/=n;
   // alpha allocated equally to both tails, every order, 3 conventions,
   // every allowed look; intersect bounds at all already completed looks.
   for(auto m:looks)if(m<=n){double a=0;for(unsigned j=0;j<m;++j)a+=c::single_whist_score3(b,i->second[j],cv)/3.;a/=m;
    double e=(hi-lo)*std::sqrt(std::log(2.*M*3*L/alpha)/(2.*m));z.lo=std::max(z.lo,a-e);z.hi=std::min(z.hi,a+e);}
   check(z.lo<=z.hi+1e-8,"empty confidence intersection");
   seenhi=std::max(seenhi,z.hi);
   if(z.estimate>best){best=z.estimate;chosenlo=z.lo;r.chosen={b,q.key.second};}
  }else ++r.unseen;
  allhi=std::max(allhi,z.hi);
 }
 check(best>-1e99,"no sampled order");r.estimate=best;r.regret=std::max(0.,allhi-chosenlo);r.restricted_regret=std::max(0.,seenhi-chosenlo);return r;
}
void run(const Item& it){
 TrickView v{it.twelve,auction(it)};reset_solver_metrics(true);auto start=std::chrono::steady_clock::now();TrickSearch s(v,seed2(it.id,1));
 const auto& cat=s.candidates();std::array<std::map<Key,Dist>,L> hs;std::array<double,L> ms{};std::array<uint64_t,L> dd{};
 // Level I stage: no finance calls. Trick distribution and candidate
 // selection by expected tricks only, all 5 denominations represented.
 for(unsigned l=0;l<L;++l){s.advance(looks[l]);for(auto& [k,ts]:s.completed())hs[l][k]=hist(ts,looks[l]);ms[l]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();dd[l]=s.requests();}
 auto before=s.requests();
 // Explicit simulated user request for Level II. Reuse completed Level I
 // trick samples; evaluating settlement adds zero DD calls.
 std::array<std::array<Certificate,3>,L> cs;
 for(unsigned l=0;l<L;++l)for(int co=0;co<3;++co)cs[l][co]=finance(s,static_cast<c::Convention>(co),looks[l]);
 check(before==s.requests(),"finance recomputed DD");
 c::ContractOrderView refview{v.twelve,v.auction,c::Convention::Sochi};reset_solver_metrics(true);Batch hold(refview,H,seed2(it.id,3));
 std::map<Key,Dist> truth;for(auto k:cat.early)truth[k]=hist(hold.get(k),H);
 std::cout<<"B2_HAND id="<<it.id<<" cohort="<<(it.id>=uniform)<<" own="<<it.own<<" twelve="<<it.twelve<<" keys="<<cat.early.size()<<" all="<<cat.all.size()<<" reused=1\n";
 for(unsigned l=0;l<L;++l){
  std::cout<<"B2_COST id="<<it.id<<" look="<<l<<" dd="<<dd[l]<<" ms="<<ms[l]<<"\n";
  for(auto& [k,h]:hs[l]){auto z=truth.at(k);auto model=cash_dist(v.twelve&~k.second,~v.twelve);
   double rps=0,modelrps=0;for(int t=1;t<=10;++t){double p=tail(h,t),q=tail(z,t),a=tail(model,t);rps+=q*(1-p)*(1-p)+(1-q)*p*p;modelrps+=q*(1-a)*(1-a)+(1-q)*a*a;}
   std::cout<<"B2_TRICK id="<<it.id<<" look="<<l<<" mode="<<k.first<<" discard="<<k.second<<" mean_error="<<mean(h)-mean(z)<<" analytic_error="<<mean(model)-mean(z)<<" rps="<<rps<<" analytic_rps="<<modelrps;
   for(int t=6;t<=10;++t)std::cout<<" p"<<t<<"="<<tail(h,t)<<" q"<<t<<"="<<tail(z,t);
   std::cout<<"\n";
  }
  for(int m=0;m<5;++m){double best=-1e100,actual=-1e100;Key chosen{};for(auto& [k,h]:hs[l])if(k.first==m){double x=mean(h);if(x>best){best=x;chosen=k;}actual=std::max(actual,mean(truth.at(k)));}
   if(best>-1e99)std::cout<<"B2_CHOICE id="<<it.id<<" look="<<l<<" mode="<<m<<" regret="<<actual-mean(truth.at(chosen))<<"\n";}
  for(int co=0;co<3;++co){auto cv=static_cast<c::Convention>(co);auto c=cs[l][co];double score=hold.score(c.chosen,cv),best=-1e100;
   for(auto k:cat.early)for(int b:levels(v.auction,k.first))best=std::max(best,hold.score({b,k.second},cv));
   std::cout<<"D1_BOUND id="<<it.id<<" look="<<l<<" co="<<co<<" bound="<<c.regret<<" restricted="<<c.restricted_regret<<" empirical="<<best-score<<" orders="<<c.orders<<" unseen="<<c.unseen<<"\n";
  }
 }
 // Reconstruct from different actual concealed partitions; only the
 // projected known cards/auction reach the evaluator.
 auto hidden=worlds(v.twelve,2,seed2(it.id,5));if(hidden[0]==hidden[1])hidden[1]=~v.twelve&~hidden[0];
 check(hidden[0]!=hidden[1],"distinct concealed allocation");
 auto project=[&](Mask h){std::array<Mask,3> hands{v.twelve,h,~v.twelve&~h};return TrickView{hands[0],v.auction};};
 TrickSearch a(project(hidden[0]),seed2(it.id,1)),b(project(hidden[1]),seed2(it.id,1));a.advance(looks[0]);b.advance(looks[0]);
 check(a.completed()==b.completed()&&a.requests()==b.requests(),"trick hidden substitution");
 for(auto& [k,t]:a.completed())check(hist(t,looks[0])==hs[0].at(k),"trick prefix mismatch");
 std::cout<<"B2_AUDIT id="<<it.id<<" swaps=1 hold_dd="<<hold.requests<<"\n";
}
}
int main(int argc,char** argv){check(argc==2,"shard");unsigned s=std::stoul(argv[1]);check(s<a3d::shards,"shard");std::cout<<std::setprecision(12);for(auto& it:b2::panel2())if(it.id%a3d::shards==s)b2::run(it);std::cout<<"B2_PASS\n";}
