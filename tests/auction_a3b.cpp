// A3 pilot: only actor-local initial state enters the selector.
// Reuse the frozen A2 harness without modifying it.
#define main auction_a2_original_main
#include "auction_a2.cpp"
#undef main
namespace a2b {
constexpr unsigned fresh=36, random_count=24, fresh_worlds=4, regression_worlds=12, fresh_shards=6;
constexpr std::array<unsigned,3> regressions{10,52,22};
// Reduced computational budgets only. Same alpha, audit budget, finite-look
// correction and acceptance logic. Escalate unresolved cases, not a new
// strategy threshold. This does not certify equivalence to full hybrid.
constexpr c::OrderConfig cheap_cfg{16,128,.05,4,128,128,512};
struct Item {a2::State state;int cohort;unsigned key,n;bool regression;};
std::uint64_t seeds(const Item& it,unsigned w,unsigned purpose){
    if(it.regression)return a2::seed(it.state.id,w,purpose);
    return 202612070000000ULL+std::uint64_t(it.key)*100000ULL+std::uint64_t(w)*100ULL+purpose;
}
std::vector<Item> panel(){
    // Exclude A1 holdings (and hence all A2 holdings). New uniform stream,
    // rejection only for duplicate hands and declared enrichment. Seats
    // and floors balanced within each cohort. Never select by outcome.
    std::set<Mask> used;
    for(unsigned i=0;i<60;++i)used.insert(a2::reproduce(i).own);
    std::mt19937_64 rng(202612070100000ULL);
    std::vector<Item> out;
    for(unsigned i=0;i<fresh;++i){
        int first=i%3,floor=((i/3)%2)*5;bool border=i>=random_count;
        int target=((i/6)%2)?-1:0;Mask own;
        for(unsigned tries=0;;++tries){
            check(tries<100000,"fresh cohort exhausted");own=misere_selection::candidate(rng);
            if(used.contains(own))continue;
            if(border&&(ordinary_margin(own,floor)!=target||misere_selection::rank_gaps(own,~own)<=11))continue;
            used.insert(own);break;
        }
        // Public prefix independently generated under frozen opponents.
        std::mt19937_64 hr(202612070200000ULL+i);
        out.push_back({{i,own,first,floor,floor?2u:0u,prefix(draw(own,first,hr),floor)},border?1:0,i,fresh_worlds,false});
    }
    for(unsigned id:regressions)out.push_back({a2::reproduce(id),2,100+id,regression_worlds,true});
    return out;
}
struct OrderResult {c::ContractOrder old,full,cheap;std::uint64_t full_dd=0,cheap_dd=0;double full_ms=0,cheap_ms=0;bool escalated=false;};
struct Cheap {c::ContractOrder order;bool accepted=false;std::uint64_t dd=0;double ms=0;};
Cheap lower_budget(const c::ContractOrderView& v,std::uint64_t s){
    auto start=std::chrono::steady_clock::now();
    auto r=c::search_order_hybrid_adaptive(v,cheap_cfg,4,s);
    check(r.final_requests<=r.final_budget,"cheap final budget");
    check(r.proven_optimum||r.confirmed||r.chosen==r.fallback,"cheap unconfirmed upgrade");
    return {r.chosen,r.proven_optimum||r.confirmed,r.requests(),
        std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()};
}
OrderResult orders(const c::ContractOrderView& v,const Item& it,unsigned w){
    OrderResult r;std::uint64_t dummy=0;double ms=0;
    r.old=a2::select(v,seeds(it,w,2),false,dummy,ms);
    if(v.auction.high==c::misere_bid){r.full=r.cheap=r.old;return r;}
    // Full reference and reduced-budget policy separately timed; reset
    // native solver cache before each. Thread-local suit cache may warm.
    // Alternate execution order to mitigate systematic warm-cache bias.
    Cheap q;
    auto full=[&](){reset_solver_metrics(true);r.full=a2::select(v,seeds(it,w,1),true,r.full_dd,r.full_ms);};
    auto low=[&](){reset_solver_metrics(true);q=lower_budget(v,seeds(it,w,1));};
    if((it.key+w+static_cast<int>(v.convention))%2){full();low();}else{low();full();}
    r.escalated=!q.accepted;r.cheap=r.escalated?r.full:q.order;
    // In a real deployment escalation incurs BOTH costs, no optimistic
    // subtraction of shared work. Reference reused only in this benchmark.
    r.cheap_dd=q.dd+(r.escalated?r.full_dd:0);
    r.cheap_ms=q.ms+(r.escalated?r.full_ms:0);
    check(v.auction.contract_allowed(r.cheap.bid)&&std::popcount(r.cheap.discard)==2&&!(r.cheap.discard&~v.twelve),"illegal cheap order");
    return r;
}
using Triplet=std::array<Outcome,3>; // legacy / full / cheap
using Results=std::array<Triplet,3>; // convention
Results evaluate(const TableDeal& d,const End& e,const Item& it,unsigned w,Audit& audit,unsigned& checks){
    Results r;
    if(e.a.owner<0){
        auto x=outcome(d,e,it.state.streak,a2::play_budget,seeds(it,w,3),audit,false);
        for(int co=0;co<3;++co)r[co]={x[co],x[co],x[co]};return r;
    }
    auto project=[&](const TableDeal& t,c::Convention cv){return c::ContractOrderView{t.hands[e.a.owner]|t.talon,e.a,cv};};
    std::map<std::pair<int,Mask>,Play> played;
    auto play_order=[&](c::ContractOrder o)->const Play&{
        auto k=std::pair{o.bid,o.discard};auto p=played.find(k);
        if(p==played.end())p=played.emplace(k,contract_play(d,e.a,a2::play_budget,seeds(it,w,3),audit,w==0,&o)).first;
        return p->second;
    };
    for(int co=0;co<3;++co){
        auto cv=static_cast<c::Convention>(co);auto v=project(d,cv);auto q=orders(v,it,w);
        if(!checks&&v.auction.high!=c::misere_bid){
            auto alt=d;std::swap(alt.hands[(e.a.owner+1)%3],alt.hands[(e.a.owner+2)%3]);
            check(alt.hands!=d.hands&&project(alt,cv).twelve==v.twelve,"invalid concealed replacement");
            auto z=orders(project(alt,cv),it,w);
            check(q.old==z.old&&q.full==z.full&&q.cheap==z.cheap&&q.escalated==z.escalated,"hidden substitution changed order");++checks;
        }
        auto pack=[&](const Play& p){return Outcome{scores(ledger(p,e.a.owner,cv),cv),e.a.owner,p.bid,p.whist,p.played,p.tricks};};
        r[co]={pack(play_order(q.old)),pack(play_order(q.full)),pack(play_order(q.cheap))};
        std::cout<<"B_ORDER key="<<it.key<<" world="<<w<<" co="<<co<<" owner="<<e.a.owner<<" floor="<<e.a.high
          <<" old_bid="<<q.old.bid<<" full_bid="<<q.full.bid<<" cheap_bid="<<q.cheap.bid
          <<" old_discard="<<q.old.discard<<" full_discard="<<q.full.discard<<" cheap_discard="<<q.cheap.discard
          <<" full_dd="<<q.full_dd<<" cheap_dd="<<q.cheap_dd<<" full_ms="<<q.full_ms<<" cheap_ms="<<q.cheap_ms<<" escalated="<<q.escalated<<"\n";
    }
    return r;
}
void record(const Item& it,unsigned w,int arm,const Results& rr){
    for(int co=0;co<3;++co){
        auto& r=rr[co];auto& a=r[0];auto& b=r[1];auto& q=r[2];check(a.owner==b.owner&&a.owner==q.owner,"auction changed");
        std::cout<<"B_CASE key="<<it.key<<" world="<<w<<" co="<<co<<" action="<<arm<<" owner="<<a.owner
          <<" old3="<<a.score[0]<<" full3="<<b.score[0]<<" cheap3="<<q.score[0]
          <<" own_full3="<<(a.owner==0?b.score[0]:a.score[0])<<" own_cheap3="<<(a.owner==0?q.score[0]:a.score[0])
          <<" old_bid="<<a.bid<<" full_bid="<<b.bid<<" cheap_bid="<<q.bid
          <<" old_played="<<a.played<<" full_played="<<b.played<<" cheap_played="<<q.played
          <<" old_tricks="<<(a.owner<0?-1:a.tricks[a.owner])<<" full_tricks="<<(b.owner<0?-1:b.tricks[b.owner])
          <<" cheap_tricks="<<(q.owner<0?-1:q.tricks[q.owner])<<"\n";
    }
}
void run(const Item& it){
    auto& st=it.state;BidView v{st.own,replay(st.first,st.floor,st.history)};auto aa=arms(v);
    int cont=c::last_bid+1;for(int a:aa)if(a>=0&&a!=c::misere_bid)cont=std::min(cont,a);
    check(v.auction.allowed(cont),"ordinary continuation missing");int baseline=bid(v);
    // Compare pass, cheapest legal ordinary continuation, actual baseline.
    // If baseline selects a different action, retain it as a third arm.
    std::set<int> actions{c::pass,cont,baseline};
    std::cout<<"B_HAND key="<<it.key<<" id="<<st.id<<" cohort="<<it.cohort<<" own="<<st.own<<" first="<<st.first<<" floor="<<st.floor
      <<" baseline="<<baseline<<" cont="<<cont<<" n="<<it.n<<" margin="<<ordinary_margin(st.own,st.floor)<<"\n";
    Audit audit;unsigned checks=0,rejected=0;std::set<Mask> pickups;
    std::mt19937_64 outer(seeds(it,0,0));
    for(unsigned w=0;w<it.n;++w){
        TableDeal d;unsigned tries=0;
        do{check(++tries<=100000,"conditional sampling exhausted");d=draw(st.own,st.first,outer);}while(prefix(d,st.floor)!=st.history);
        rejected+=tries-1;pickups.insert(d.talon);
        BidView x{d.hands[0],replay(st.first,st.floor,st.history)};check(x.own==v.own&&arms(x)==aa&&bid(x)==baseline,"concealed bid view changed");
        std::map<std::pair<int,int>,Results> cache;
        for(int a:actions){
            auto e=finish(d,v,a);auto k=std::pair{e.a.owner,e.a.high};
            auto p=cache.find(k);
            if(p==cache.end())p=cache.emplace(k,evaluate(d,e,it,w,audit,checks)).first;
            record(it,w,a,p->second);
        }
        std::cout<<"B_WORLD key="<<it.key<<" world="<<w<<" pickup="<<d.talon<<" tries="<<tries<<"\n";
    }
    check(audit.views==30*audit.played_games,"play census");
    std::cout<<"B_AUDIT key="<<it.key<<" n="<<it.n<<" rejected="<<rejected<<" pickups="<<pickups.size()
      <<" declaration_swaps="<<checks<<" played_games="<<audit.played_games<<" views="<<audit.views
      <<" swaps="<<audit.swaps<<" distinct="<<audit.distinct<<" raspas_views="<<audit.raspas_views<<"\n";
}
}
namespace a3 {
constexpr unsigned N=24, uniform=12, shards=12, train=4, cap=8, test=8;
using State=a2::State;
struct View {Mask own;int first,floor;unsigned streak;std::vector<int> history;};
static_assert(!std::is_constructible_v<View,TableDeal>);
struct Sample {std::array<double,3> delta{},base{};};
struct Cost {uint64_t dd=0,escalations=0,orders=0; double ms=0; Audit audit;};
uint64_t seed(unsigned id,unsigned w,unsigned purpose){return 202612090000000ULL+uint64_t(id)*100000ULL+uint64_t(w)*100ULL+purpose;}
std::vector<State> panel(){
 std::set<Mask> used;for(unsigned i=0;i<60;++i)used.insert(a2::reproduce(i).own);
 for(auto& x:a2b::panel())used.insert(x.state.own);
 std::mt19937_64 rng(202612090100000ULL);std::vector<State> out;
 for(unsigned i=0;i<N;++i){
  int first=i%3,floor=((i/3)%2)*5;Mask own;
  for(unsigned t=0;;++t){check(t<100000,"panel exhausted");own=misere_selection::candidate(rng);
   if(used.contains(own))continue;
   if(i>=uniform&&(ordinary_margin(own,floor)!=((i/6)%2?-1:0)||misere_selection::rank_gaps(own,~own)<=11))continue;
   used.insert(own);break;}
  std::mt19937_64 hr(seed(i,0,9));out.push_back({i,own,first,floor,floor?2u:0u,prefix(draw(own,first,hr),floor)});
 }return out;
}
int continuation(const BidView& v){for(int a:arms(v))if(a>=0&&a!=c::misere_bid)return a;throw std::logic_error("no continuation");}
using Pay=std::array<double,3>;
Pay evaluate(const TableDeal& d,const End& e,const View& v,unsigned id,unsigned w,Cost& cost){
 Pay r{};
 if(e.a.owner<0){auto x=outcome(d,e,v.streak,a2::play_budget,seed(id,w,3),cost.audit,false);for(int co=0;co<3;++co)r[co]=x[co].score[0]/3.;return r;}
 std::map<std::pair<int,Mask>,Play> played;
 for(int co=0;co<3;++co){
  auto cv=static_cast<c::Convention>(co);c::ContractOrderView local{d.hands[e.a.owner]|d.talon,e.a,cv};
  c::ContractOrder o;
  if(e.a.high==c::misere_bid){uint64_t dd=0;double ms=0;o=a2::select(local,seed(id,w,2),false,dd,ms);}
  else{reset_solver_metrics(true);auto q=a2b::lower_budget(local,seed(id,w,1));o=q.order;cost.dd+=q.dd;cost.ms+=q.ms;++cost.orders;
   if(!q.accepted){uint64_t dd=0;double ms=0;reset_solver_metrics(true);o=a2::select(local,seed(id,w,1),true,dd,ms);cost.dd+=dd;cost.ms+=ms;++cost.escalations;}}
  check(e.a.contract_allowed(o.bid)&&std::popcount(o.discard)==2&&!(o.discard&~local.twelve),"illegal order");
  auto k=std::pair{o.bid,o.discard};auto p=played.find(k);
  if(p==played.end())p=played.emplace(k,contract_play(d,e.a,a2::play_budget,seed(id,w,3),cost.audit,w==0,&o)).first;
  r[co]=scores(ledger(p->second,e.a.owner,cv),cv)[0]/3.;
 }return r;
}
// No actual deal argument: all hypothetical worlds sampled from actor view.
Sample sample(const View& v,unsigned id,unsigned w,Cost& cost){
 std::mt19937_64 rng(seed(id,w,0));TableDeal d;unsigned tries=0;
 do{check(++tries<=100000,"conditional rejection cap");d=draw(v.own,v.first,rng);}while(prefix(d,v.floor)!=v.history);
 BidView b{v.own,replay(v.first,v.floor,v.history)};int cont=continuation(b),base=bid(b);
 std::map<std::pair<int,int>,Pay> cache;
 auto val=[&](int a){auto e=finish(d,b,a);auto k=std::pair{e.a.owner,e.a.high};auto p=cache.find(k);if(p==cache.end())p=cache.emplace(k,evaluate(d,e,v,id,w,cost)).first;return p->second;};
 auto p=val(c::pass),q=val(cont),z=val(base);Sample s;
 for(int co=0;co<3;++co){s.delta[co]=q[co]-p[co];s.base[co]=z[co]-p[co];}return s;
}
struct Choice{std::array<int,3> action{};unsigned n=0;};
Choice choose(const View& v,unsigned id,Cost& cost){
 BidView b{v.own,replay(v.first,v.floor,v.history)};int cont=continuation(b),base=bid(b);
 Choice out;out.action.fill(base);std::array<double,3> sum{},sq{};std::array<bool,3> done{};
 // Two prespecified looks. Student intervals are a heuristic pilot,
 // NOT an anytime-valid or guaranteed coverage procedure.
 for(unsigned w=0;w<cap;++w){auto s=sample(v,id,w,cost);++out.n;
  for(int co=0;co<3;++co){sum[co]+=s.delta[co];sq[co]+=s.delta[co]*s.delta[co];}
  if(out.n!=train&&out.n!=cap)continue;
  double n=out.n,t=out.n==train?4.1765:2.8412; // two-sided 97.5% t, df 3/7
  for(int co=0;co<3;++co)if(!done[co]){
   double m=sum[co]/n,se=std::sqrt(std::max(0.,(sq[co]-sum[co]*sum[co]/n)/(n*(n-1))));
   // Zero variance in tiny samples is not evidence of certainty.
   if(se>0&&m-t*se>0){out.action[co]=cont;done[co]=true;}
   else if(se>0&&m+t*se<0){out.action[co]=c::pass;done[co]=true;}
  }
  if(std::all_of(done.begin(),done.end(),[](bool x){return x;}))break;
 }return out;
}
void run(const State& st){
 View v{st.own,st.first,st.floor,st.streak,st.history};Cost fit,hold;
 BidView b{v.own,replay(v.first,v.floor,v.history)};int base=bid(b),cont=continuation(b);
 auto start=std::chrono::steady_clock::now();auto ch=choose(v,st.id,fit);
 double fit_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 std::cout<<"A3_HAND id="<<st.id<<" cohort="<<(st.id>=uniform)<<" own="<<st.own<<" baseline="<<base<<" cont="<<cont<<" n="<<ch.n<<" dd="<<fit.dd<<" orders="<<fit.orders<<" escalated="<<fit.escalations<<" ms="<<fit_ms<<" views="<<fit.audit.views<<" swaps="<<fit.audit.swaps<<"\n";
 for(unsigned w=0;w<test;++w){auto s=sample(v,st.id,100+w,hold);
  for(int co=0;co<3;++co){int a=ch.action[co];double u=a==base?s.base[co]:a==cont?s.delta[co]:0.;
   std::cout<<"A3_CASE id="<<st.id<<" co="<<co<<" w="<<w<<" action="<<a<<" gain="<<u-s.base[co]<<" delta="<<s.delta[co]<<" base="<<s.base[co]<<"\n";}}
 check(fit.audit.views==30*fit.audit.played_games&&hold.audit.views==30*hold.audit.played_games,"play census");
 std::cout<<"A3_HOLD id="<<st.id<<" dd="<<hold.dd<<" views="<<hold.audit.views<<" swaps="<<hold.audit.swaps<<"\n";
}
}
namespace a3b {
constexpr unsigned n=24,uniform=12,shards=12,proxy_n=64,verify_n=4,hold_n=8;
using a3::View;using a3::Pay;using a3::Sample;
uint64_t seed(unsigned id,unsigned w,unsigned p){return 202612100000000ULL+uint64_t(id)*100000ULL+uint64_t(w)*100ULL+p;}
std::vector<a2::State> panel(){
 std::set<Mask> used;for(unsigned i=0;i<60;++i)used.insert(a2::reproduce(i).own);
 for(auto& x:a2b::panel())used.insert(x.state.own);
 for(auto& x:a3::panel())used.insert(x.own);
 std::mt19937_64 rng(202612100100000ULL);std::vector<a2::State> out;
 for(unsigned i=0;i<n;++i){int first=i%3,floor=((i/3)%2)*5;Mask own;
  for(unsigned t=0;;++t){check(t<100000,"panel exhausted");own=misere_selection::candidate(rng);
   if(used.contains(own))continue;
   if(i>=uniform&&(ordinary_margin(own,floor)!=((i/6)%2?-1:0)||misere_selection::rank_gaps(own,~own)<=11))continue;
   used.insert(own);break;}
  std::mt19937_64 hr(seed(i,0,9));out.push_back({i,own,first,floor,floor?2u:0u,prefix(draw(own,first,hr),floor)});
 }return out;
}
// Cheap zero-DD tactical proxy: maximize own side's current trick result;
// play weakest winning card or weakest discard; misere reverses declarer
// objective. Not a calibrated play model. Inputs only actor-local.
bool beats(int a,int b,int trump){return a/8==b/8?a<b:(a/8==trump&&b/8!=trump);}
int proxy_move(const InformationSet& x){
 Mask m=x.own;int win=-1,wi=-1;
 if(!x.table.empty()){Mask f=m&(Mask(255)<<(8*(x.table[0]/8)));
  if(f)m=f;else if(x.trump!=no_trump){f=m&(Mask(255)<<(8*x.trump));if(f)m=f;}
  win=x.table[0];wi=x.leader;
  for(unsigned i=1;i<x.table.size();++i)if(beats(x.table[i],win,x.trump)){win=x.table[i];wi=(x.leader+i)%3;}
 }
 bool dec=x.observer==x.declarer;int best=-1,priority=-1;
 for(;m;m&=m-1){int k=std::countr_zero(m);bool wins=win<0||beats(k,win,x.trump);int actor=wins?x.observer:wi;
  bool good=x.misere?actor!=x.declarer:((actor==x.declarer)==dec);
  if(x.misere&&!dec)good=actor==x.declarer;
  int p=16*int(good)+(k%8); // lexicographic: objective, then weaker rank (0 strongest).
  // On lead use strongest rank in ordinary contracts; weakest on misere declarer's lead.
  if(win<0)p=(x.misere&&dec)?k%8:7-k%8;
  if(p>priority){priority=p;best=k;}
 }check(best>=0,"proxy no move");return best;
}
Play proxy_play(const TableDeal& d,const c::Auction& a,uint64_t key,Audit& audit){
 Play p;p.bid=a.high;p.discard=c::discard_bot(d.hands[a.owner]|d.talon,p.bid,key);
 auto q=c::contract(d,a.owner,p.bid,p.discard);
 if(!q.misere)for(int i=0;i<3;++i)if(i!=a.owner&&c::whist_bot(q.hand[i],p.bid))p.whist|=1u<<i;
 if(!q.misere&&!p.whist)return p;
 p.played=true;++audit.played_games;PublicPlay pub(d.leader,a.owner,q.trump,d.talon);
 for(unsigned ply=0;ply<30;++ply){int who=q.next();check(who==pub.next(),"proxy turn");
  auto x=pub.view(q.hand[who],who==a.owner?p.discard:0);x.misere=q.misere;
  int k=proxy_move(x);check(legal(q)&bit(k),"proxy illegal");++audit.views;
  q=play(q,k).first;pub.observe(k);
 }p.tricks=pub.tricks;check(std::accumulate(p.tricks.begin(),p.tricks.end(),0)==10,"proxy trick mass");return p;
}
Sample proxy(const View& v,unsigned id,unsigned w,Audit& audit){
 std::mt19937_64 rng(seed(id,w,0));TableDeal d;unsigned tries=0;
 do{check(++tries<=100000,"proxy rejection cap");d=draw(v.own,v.first,rng);}while(prefix(d,v.floor)!=v.history);
 BidView b{v.own,replay(v.first,v.floor,v.history)};int cont=a3::continuation(b),base=bid(b);
 std::map<std::pair<int,int>,Pay> cache;
 auto val=[&](int a){auto e=finish(d,b,a);auto k=std::pair{e.a.owner,e.a.high};auto it=cache.find(k);if(it!=cache.end())return it->second;
  Pay p{};if(e.a.owner<0){auto x=outcome(d,e,v.streak,a2::play_budget,seed(id,w,3),audit,false);for(int co=0;co<3;++co)p[co]=x[co].score[0]/3.;}
  else{auto q=proxy_play(d,e.a,seed(id,w,2),audit);for(int co=0;co<3;++co){auto cv=static_cast<c::Convention>(co);p[co]=scores(ledger(q,e.a.owner,cv),cv)[0]/3.;}}
  cache.emplace(k,p);return p;};
 auto p=val(c::pass),q=val(cont),z=val(base);Sample s;for(int co=0;co<3;++co){s.delta[co]=q[co]-p[co];s.base[co]=z[co]-p[co];}return s;
}
double value(const Sample& s,int co,int a,int base,int cont){return a==base?s.base[co]:a==cont?s.delta[co]:0.;}
struct Proposal{std::array<int,3> a;std::array<double,3> gain;};
Proposal propose(const View& v,unsigned id,Audit& audit){
 BidView b{v.own,replay(v.first,v.floor,v.history)};int base=bid(b),cont=a3::continuation(b);Proposal p;p.a.fill(base);p.gain.fill(0);
 std::array<double,3> d{},z{};for(unsigned w=0;w<proxy_n;++w){auto s=proxy(v,id,w,audit);for(int co=0;co<3;++co){d[co]+=s.delta[co];z[co]+=s.base[co];}}
 for(int co=0;co<3;++co){double best=z[co];if(0>best){best=0;p.a[co]=c::pass;}if(d[co]>best){best=d[co];p.a[co]=cont;}p.gain[co]=(best-z[co])/proxy_n;}
 return p;
}
void run(const a2::State& st){
 View v{st.own,st.first,st.floor,st.streak,st.history};BidView b{v.own,replay(v.first,v.floor,v.history)};int base=bid(b),cont=a3::continuation(b);
 // Screening ablation: near existing threshold, not a calibrated rule.
 int margin=ordinary_margin(v.own,cont);bool screen=std::abs(margin)<=1;
 Audit audit;a3::Cost verify,hold;auto start=std::chrono::steady_clock::now();auto p=propose(v,st.id,audit);
 double proxy_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 // Actual concealed allocation never enters proposal. Check two compatible
 // hypothetical hidden allocations project to identical view and decision.
 std::mt19937_64 rng(seed(st.id,0,8));TableDeal d1,d2;unsigned tries=0;
 do{check(++tries<100000,"audit draw");d1=draw(v.own,v.first,rng);}while(prefix(d1,v.floor)!=v.history);
 tries=0;do{check(++tries<100000,"audit distinct draw");d2=draw(v.own,v.first,rng);}while(prefix(d2,v.floor)!=v.history||(d1.hands==d2.hands&&d1.talon==d2.talon));
 auto project=[&](const TableDeal& d){return View{d.hands[0],v.first,v.floor,v.streak,prefix(d,v.floor)};};
 Audit aa;auto p1=propose(project(d1),st.id,aa),p2=propose(project(d2),st.id,aa);check(p.a==p1.a&&p.a==p2.a&&p.gain==p1.gain&&p.gain==p2.gain,"proxy hidden substitution");
 std::array<int,3> screened,verified;screened.fill(base);verified.fill(base);
 bool escalate=false;for(int co=0;co<3;++co)if(screen&&p.a[co]!=base){screened[co]=p.a[co];escalate=true;}
 // Fixed four-world independent verification; mean-positive only.
 // Exploratory gate, no claim of statistical significance.
 double verify_ms=0;
 if(escalate){auto t=std::chrono::steady_clock::now();std::array<double,3> sum{};
  for(unsigned w=0;w<verify_n;++w){auto s=a3::sample(v,st.id+1000,200+w,verify);for(int co=0;co<3;++co)sum[co]+=value(s,co,screened[co],base,cont)-s.base[co];}
  for(int co=0;co<3;++co)if(sum[co]>0)verified[co]=screened[co];
  verify_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();}
 std::cout<<"A3B_HAND id="<<st.id<<" cohort="<<(st.id>=uniform)<<" own="<<st.own<<" margin="<<margin<<" screen="<<screen<<" escalate="<<escalate<<" proxy_ms="<<proxy_ms<<" verify_ms="<<verify_ms<<" dd="<<verify.dd<<" views="<<audit.views<<" swaps=1\n";
 for(unsigned w=0;w<hold_n;++w){auto s=a3::sample(v,st.id+1000,400+w,hold);
  for(int co=0;co<3;++co)std::cout<<"A3B_CASE id="<<st.id<<" co="<<co<<" w="<<w<<" baseline="<<base<<" cont="<<cont<<" pa="<<p.a[co]<<" sa="<<screened[co]<<" va="<<verified[co]<<" proxy="<<value(s,co,p.a[co],base,cont)-s.base[co]<<" screened="<<value(s,co,screened[co],base,cont)-s.base[co]<<" verified="<<value(s,co,verified[co],base,cont)-s.base[co]<<" opportunity="<<s.delta[co]<<" base="<<s.base[co]<<" predicted="<<p.gain[co]<<"\n";}
 check(audit.views==30*audit.played_games&&verify.audit.views==30*verify.audit.played_games&&hold.audit.views==30*hold.audit.played_games,"play census");
 std::cout<<"A3B_HOLD id="<<st.id<<" dd="<<hold.dd<<" views="<<hold.audit.views<<"\n";
}
}
int main(int argc,char** argv){check(argc==2,"shard");unsigned s=std::stoul(argv[1]);check(s<a3b::shards,"shard");std::cout<<std::setprecision(12);for(auto& x:a3b::panel())if(x.id%a3b::shards==s)a3b::run(x);std::cout<<"A3B_PASS\n";}
