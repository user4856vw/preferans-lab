// D0/C0: cumulative bounded DD checkpoints and prospective difficulty features.
#define main frozen_a3d_main
#include "auction_a3d.cpp"
#undef main
#include "decision_control.hpp"
namespace d0 {
using namespace a3d;
constexpr unsigned S=6;
constexpr std::array<unsigned,S> K{5,5,8,16,16,32},W{4,8,8,8,16,16};
uint64_t rngseed(unsigned id,unsigned p){return 202612130000000ULL+uint64_t(id)*10000ULL+p;}
std::vector<Item> fresh(){
 std::set<Mask> used,tw;for(auto& i:panel()){used.insert(i.own);tw.insert(i.twelve);}
 std::mt19937_64 rng(202612130100000ULL);std::vector<Item> out;
 for(unsigned i=0;i<N;++i){int first=i%3,floor=((i/3)%2)*5;bool border=i>=uniform;
  for(unsigned t=0;;++t){check(t<100000,"panel cap");Mask own=misere_selection::candidate(rng);if(used.contains(own))continue;
   if(border&&(margin(own,floor)!=((i/6)%2?-1:0)||misere_selection::rank_gaps(own,~own)<=11))continue;
   std::vector<int> rest;for(Mask m=~own;m;m&=m-1)rest.push_back(std::countr_zero(m));std::shuffle(rest.begin(),rest.end(),rng);
   Mask twelve=own|bit(rest[0])|bit(rest[1]);if(tw.contains(twelve))continue;
   used.insert(own);tw.insert(twelve);out.push_back({i,own,twelve,first,floor});break;}
 }return out;
}
struct Snapshot{Orders order;std::array<double,3> gap{},risk{},estimate{};uint64_t dd=0,cells=0;};
class Search{
 c::ContractOrderView v;std::vector<Key> keys;std::vector<Mask> draws;
 std::map<Key,std::vector<int>> cache;uint64_t dd=0,cells=0;
public:
 Search(c::ContractOrderView view,std::vector<Key> ranking,uint64_t seed):v(view),keys(std::move(ranking)),draws(worlds(v.twelve,W.back(),seed)){}
 uint64_t requests()const{return dd;}
 uint64_t completed()const{return cells;}
 // Pause at complete key/world cells; cancellation inside a solve leaves
 // that cell uncommitted. No actual concealed deal is accepted.
 bool advance(unsigned k,unsigned w,uint64_t allowance){
  k=std::min<unsigned>(k,keys.size());uint64_t used=0;
  for(unsigned j=0;j<k;++j){Key key=keys[j];auto& ts=cache[key];auto ls=levels(v.auction,key.first);
   int lower=c::cash_certificate(v,{ls.front(),key.second}).lower();
   Position p;p.declarer=v.auction.owner;p.leader=v.auction.first;p.trump=key.first;p.hand[p.declarer]=v.twelve&~key.second;
   while(ts.size()<w){if(used==allowance)return false;
    decision_checkpoint();int t=10;
    if(lower!=10){auto h=draws[ts.size()];p.hand[(p.declarer+1)%3]=h;p.hand[(p.declarer+2)%3]=~v.twelve&~h;validate(p);t=optimized(p);++dd;}
    check(t>=lower&&t<=10,"cash certificate");ts.push_back(t);++cells;++used;
   }
  }return true;
 }
 Snapshot snapshot(unsigned k,unsigned w)const{
  k=std::min<unsigned>(k,keys.size());Snapshot s;s.dd=dd;s.cells=cells;
  for(int co=0;co<3;++co){auto cv=static_cast<c::Convention>(co);double best=-1e100,second=-1e100;Key winner{};unsigned fail=0;
   for(unsigned j=0;j<k;++j){auto key=keys[j];auto& ts=cache.at(key);check(ts.size()>=w,"incomplete checkpoint");double local=-1e100;c::ContractOrder chosen{};
    for(int bid:levels(v.auction,key.first)){double q=0;for(unsigned i=0;i<w;++i)q+=c::single_whist_score3(bid,ts[i],cv)/3.;q/=w;
     if(q>local||(q==local&&std::pair{bid,key.second}<std::pair{chosen.bid,chosen.discard})){local=q;chosen={bid,key.second};}}
    if(local>best||(local==best&&std::pair{chosen.bid,chosen.discard}<std::pair{s.order[co].bid,s.order[co].discard})){second=best;best=local;s.order[co]=chosen;winner=key;}
    else second=std::max(second,local);
   }
   auto& ts=cache.at(winner);for(unsigned i=0;i<w;++i)fail+=ts[i]<c::level(s.order[co].bid);
   s.gap[co]=best-second;s.risk[co]=double(fail)/w;s.estimate[co]=best;
  }return s;
 }
};
void run(const Item& it){
 auto a=auction(it);c::ContractOrderView v{it.twelve,a,c::Convention::Sochi};
 auto t0=std::chrono::steady_clock::now();auto r=rank(v,rngseed(it.id,1));double rankms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();
 reset_solver_metrics(true);Search search(v,r.strength,rngseed(it.id,2));std::array<Snapshot,S> snaps;
 auto start=std::chrono::steady_clock::now();
 // Deliberate partial checkpoint, cancellation, and resume. No completed
 // cell may be recomputed by the search state machine.
 check(!search.advance(K[0],W[0],7),"expected partial checkpoint");
 auto cells=search.completed(),dd=search.requests();check(cells==7,"partial count");
 DecisionControl ctrl;ctrl.cancel();bool cancelled=false;
 try{DecisionScope scope(ctrl);search.advance(K[0],W[0],1);}catch(const DecisionCancelled&){cancelled=true;}
 check(cancelled&&search.completed()==cells&&search.requests()==dd,"cancelled state changed");
 for(unsigned j=0;j<S;++j){check(search.advance(K[j],W[j],10000),"checkpoint incomplete");snaps[j]=search.snapshot(K[j],W[j]);
  unsigned expected=std::min<unsigned>(K[j],r.strength.size())*W[j];check(snaps[j].cells==expected&&snaps[j].dd<=expected,"cumulative cap");
  auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  std::cout<<"D0_STAGE id="<<it.id<<" stage="<<j<<" cells="<<snaps[j].cells<<" dd="<<snaps[j].dd<<" ms="<<ms<<"\n";
 }
 // Fixed-budget differential at every checkpoint, same prefix of draws.
 for(unsigned j=0;j<S;++j){auto f=fit(v,{prefix_keys(r.strength,K[j]),W[j],false},rngseed(it.id,2));
  check(f.o==snaps[j].order&&f.dd==snaps[j].dd,"cumulative/fixed mismatch");}
 // A2b reference, frozen budgets; expensive comparator only, not player path.
 Orders ref;uint64_t refdd=0;double refms=0;
 for(int co=0;co<3;++co){c::ContractOrderView z{v.twelve,a,static_cast<c::Convention>(co)};reset_solver_metrics(true);auto t=std::chrono::steady_clock::now();
  auto q=c::search_order_hybrid_adaptive(z,{16,128,.05,4,128,128,512},4,rngseed(it.id,3));refdd+=q.requests();check(q.final_requests<=q.final_budget,"cheap budget");
  if(q.proven_optimum||q.confirmed)ref[co]=q.chosen;
  else{reset_solver_metrics(true);auto f=c::search_order_hybrid_adaptive(z,{32,512,.05,4,128,512,2048},4,rngseed(it.id,3));refdd+=f.requests();check(f.final_requests<=f.final_budget&&(f.proven_optimum||f.confirmed||f.chosen==f.fallback),"full gate");ref[co]=f.chosen;}
  refms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();}
 // Prospective features: no reference or holdout values influence them.
 int longest=0,voids=0;for(int s=0;s<4;++s){int l=std::popcount(v.twelve&(Mask(255)<<(8*s)));longest=std::max(longest,l);voids+=l==0;}
 c::ContractOrder b{a.high,r.baseline.second};int cash=c::cash_certificate(v,b).lower();
 std::cout<<"C0_HAND id="<<it.id<<" cohort="<<(it.id>=uniform)<<" own="<<it.own<<" twelve="<<it.twelve<<" first="<<it.first<<" floor="<<it.floor<<" keys="<<r.all<<" margin="<<margin(it.own,it.floor)<<" longest="<<longest<<" voids="<<voids<<" cash="<<cash<<" rank_ms="<<rankms<<" ref_dd="<<refdd<<" ref_ms="<<refms<<" cancel=1\n";
 reset_solver_metrics(true);Batch hold(v,hold_n,rngseed(it.id,4));
 for(int co=0;co<3;++co){auto cv=static_cast<c::Convention>(co);double base=hold.score(b,cv),reference=hold.score(ref[co],cv),last=hold.score(snaps.back().order[co],cv);
  for(unsigned j=0;j<S;++j){auto o=snaps[j].order[co];double score=hold.score(o,cv);auto& ts=hold.get(key(v.twelve,o));auto& rs=hold.get(key(v.twelve,ref[co]));double worst=0;unsigned down=0;
   for(unsigned w=0;w<hold_n;++w){double d=(c::single_whist_score3(o.bid,ts[w],cv)-c::single_whist_score3(ref[co].bid,rs[w],cv))/3.;worst=std::min(worst,d);down+=d<0;}
   std::cout<<"C0_CASE id="<<it.id<<" co="<<co<<" stage="<<j<<" gap="<<snaps[j].gap[co]<<" risk="<<snaps[j].risk[co]<<" estimate="<<snaps[j].estimate[co]<<" gain="<<score-base<<" deficit="<<reference-score<<" future="<<last-score<<" down="<<down<<" worst="<<worst<<" changed="<<(o!=snaps[0].order[co])<<"\n";
  }}
 std::cout<<"D0_HOLD id="<<it.id<<" dd="<<hold.requests<<"\n";
}
}
int main(int argc,char** argv){check(argc==2,"shard");unsigned s=std::stoul(argv[1]);check(s<a3d::shards,"shard");std::cout<<std::setprecision(12);for(auto& it:d0::fresh())if(it.id%a3d::shards==s)d0::run(it);std::cout<<"D0_PASS\n";}
