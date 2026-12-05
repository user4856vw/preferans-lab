#include "contract_closed_harness.hpp"
#include "hybrid_suit.hpp"
#include "erik_misere.hpp"
#include "raspas_clean_profile.hpp"
#include <set>
#include <limits>
#include <numeric>
#include <cmath>
#include <chrono>
#include <string_view>
namespace em=pref::research::erik_misere;
namespace hy=c::hybrid;
namespace rs=pref::research;
constexpr unsigned N=24,dd_worlds=128;
constexpr c::OrderConfig order_cfg{32,512,.05,4,128,512,2048};
unsigned suit_mask(std::string_view s){
    unsigned m=0;for(char ch:s){auto i=std::string_view("AKQJT987").find(ch);check(i<8,"rank");m|=1u<<i;}return m;
}
std::vector<Mask> discards(Mask twelve){
    std::vector<Mask> out;
    for(Mask a=twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)out.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));
    check(out.size()==66,"discard count");return out;
}
std::vector<Mask> sample_worlds(Mask twelve,unsigned n,std::uint64_t seed){
    std::vector<int> cards;for(Mask a=~twelve;a;a&=a-1)cards.push_back(std::countr_zero(a));
    check(cards.size()==20,"world cards");std::mt19937_64 rng(seed);
    std::vector<Mask> out;
    for(unsigned i=0;i<n;++i){auto q=cards;std::shuffle(q.begin(),q.end(),rng);Mask m=0;for(int j=0;j<10;++j)m|=bit(q[j]);out.push_back(m);}
    return out;
}
Position hypothetical(Mask twelve,Mask dead,Mask opp,int lead){
    check(std::popcount(opp)==10&&!(opp&twelve),"invalid hypothetical hand");
    Position p;p.misere=true;p.trump=no_trump;p.declarer=0;p.leader=lead;
    p.hand={twelve&~dead,opp,~twelve&~opp};validate(p);return p;
}
// Reference direct census over full allocations, not convolution. Frozen
// single-suit model evaluated once for each subset. Two modes, two hands.
void direct_check(em::Tables& t,Mask twelve,Mask dead){
    em::Catch solver;bool safe[2][4][256]{};
    for(int s=0;s<4;++s){
        unsigned own=((twelve&~dead)>>(8*s))&255u,u=(~twelve>>(8*s))&255u;
        for(unsigned a=u;;a=(a-1)&u){for(int j=0;j<2;++j)safe[j][s][a]=!solver.solve({own,a,u^a},j);if(!a)break;}
    }
    std::vector<int> free;for(Mask m=~twelve;m;m&=m-1)free.push_back(std::countr_zero(m));
    std::array<std::uint64_t,2> mass{};unsigned worlds=0;
    for(unsigned a=0;a<(1u<<20);++a)if(std::popcount(a)==10){
        Mask opp=0;for(unsigned i=0;i<20;++i)if(a&(1u<<i))opp|=bit(free[i]);
        for(int j=0;j<2;++j){bool ok=true;for(int s=0;s<4;++s)ok&=safe[j][s][(opp>>(8*s))&255u];mass[j]+=ok;}
        ++worlds;
    }
    check(worlds==em::population&&mass==em::safe_mass(t,twelve,dead),"misere DP differential");
    std::cout<<"MISERE_DP worlds="<<worlds<<" safe0="<<mass[0]<<" safe1="<<mass[1]<<"\n";
}
struct Choices {std::array<Mask,3> dead{};std::array<std::array<std::uint64_t,2>,3> safe{};};
Choices choose(em::Tables& tables,Mask twelve,std::uint64_t seed){
    Choices out;std::mt19937_64 rng(seed);
    out.dead[0]=misere_selection::select_discard(twelve,rng);
    out.safe[0]=em::safe_mass(tables,twelve,out.dead[0]);
    for(int j=1;j<=2;++j){out.dead[j]=out.dead[0];out.safe[j]=out.safe[0];}
    for(auto d:discards(twelve)){
        auto s=em::safe_mass(tables,twelve,d);
        for(int j=1;j<=2;++j){
            // Pure ablation of vulnerability ranking. Ties prefer original
            // discard when it is a maximizer, then lower existing rank gaps,
            // then deterministic mask order. No fitted tradeoff.
            int a=misere_selection::rank_gaps(twelve&~d,~twelve),b=misere_selection::rank_gaps(twelve&~out.dead[j],~twelve);
            if(s[j-1]>out.safe[j][j-1]||(s[j-1]==out.safe[j][j-1]&&out.dead[j]!=out.dead[0]&&
                (a<b||(a==b&&d<out.dead[j])))){out.dead[j]=d;out.safe[j]=s;}
        }
    }
    return out;
}
int utility(int tricks){return tricks==0?1:-tricks;}
int closed(const TableDeal& deal,Mask dead,unsigned samples,DecisionPolicy policy,std::uint64_t seed,Counters& counts){
    auto initial=table_contract(deal,5,dead),p=initial;
    PublicPlay pub(deal.leader,0,no_trump,deal.talon);std::vector<int> path;std::mt19937_64 rng(seed);
    for(unsigned ply=0;ply<30;++ply){
        int actor=p.next();check(actor==pub.next(),"public turn");
        auto x=pub.view(p.hand[actor],actor==0?dead:0);x.misere=true;
        auto ref=table_replay(initial,deal.talon,path);
        check(same(x,table_information(ref,dead,false)),"misere public projection");
        ++counts.views;auto key=rng();
        int card=decision(x,pub.tricks[0],samples,key,policy);++counts.decisions;
        if(ply==0||ply==1||ply==2||ply==9||ply==17){
            PreparedSampler sampler(x);std::mt19937_64 rr(key^0x9e3779b97f4a7c15ULL);
            auto alt=sampler.draw(rr);counts.distinct+=alt.hand!=p.hand;
            ref.p=alt;auto hidden=pub.available&~(alt.hand[0]|alt.hand[1]|alt.hand[2]);
            auto y=table_information(ref,hidden,false);
            check(same(x,y),"concealed substitution changed view");
            check(decision(y,pub.tricks[0],samples,key,policy)==card,"concealed substitution changed decision");++counts.swap;
        }
        check(legal(p)&bit(card),"illegal closed play");
        p=play(p,card).first;pub.observe(card);path.push_back(card);
        check(p.leader==pub.leader&&p.table==pub.table,"public winner");
    }
    check(std::accumulate(pub.tricks.begin(),pub.tricks.end(),0)==10,"trick mass");
    return pub.tricks[0];
}
void misere(unsigned shard){
    em::Tables tables;std::mt19937_64 deals(202612051101ULL);
    unsigned eligible=0,offers=0,executed=0,swaps=0;Counters counts;
    while(eligible<N&&offers<10000){
        // Eligibility determined solely by own prebid hand, using existing
        // bid heuristic threshold. Not conditioned on pickup or DD results.
        auto ds=deals();auto d=table_deal(ds,eligible%3);++offers;
        if(misere_selection::rank_gaps(d.hands[0],~d.hands[0])>11)continue;
        unsigned id=eligible++;
        if(id%2!=shard)continue;
        Mask twelve=d.hands[0]|d.talon;
        const auto as=202612051102ULL+id,hs=202612051103ULL+id,ps=202612051104ULL+id;
        auto start=std::chrono::steady_clock::now();auto ch=choose(tables,twelve,as);
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(id==shard){
            direct_check(tables,twelve,ch.dead[0]);direct_check(tables,twelve,ch.dead[2]);
            auto alt=d;std::swap(alt.hands[1],alt.hands[2]);
            check(choose(tables,alt.hands[0]|alt.talon,as).dead==ch.dead,"hidden selection");++swaps;
        }
        auto worlds=sample_worlds(twelve,dd_worlds,hs);
        int tricks[3][dd_worlds]{};int actual[3]{},plays[3][2]{};
        for(int j=0;j<3;++j){
            int prior=-1;for(int k=0;k<j;++k)if(ch.dead[j]==ch.dead[k]){prior=k;break;}
            if(prior>=0){
                std::copy(std::begin(tricks[prior]),std::end(tricks[prior]),std::begin(tricks[j]));
                actual[j]=actual[prior];std::copy(std::begin(plays[prior]),std::end(plays[prior]),std::begin(plays[j]));
                continue;
            }
            for(unsigned k=0;k<dd_worlds;++k)tricks[j][k]=optimized(hypothetical(twelve,ch.dead[j],worlds[k],d.leader));
            actual[j]=optimized(table_contract(d,5,ch.dead[j]));
            plays[j][0]=closed(d,ch.dead[j],16,DecisionPolicy::Vote,ps,counts);
            plays[j][1]=closed(d,ch.dead[j],32,DecisionPolicy::ScoreSochi,ps,counts);executed+=2;
        }
        for(int j=0;j<3;++j){
            int sum=0,zero=0,delta=0,down=0,worst=100;
            for(unsigned k=0;k<dd_worlds;++k){
                int t=tricks[j][k],g=utility(t)-utility(tricks[0][k]);sum+=t;zero+=t==0;delta+=g;down+=g<0;worst=std::min(worst,g);
            }
            std::cout<<"M_CASE id="<<id<<" lead="<<d.leader<<" variant="<<j<<" own="<<d.hands[0]<<" pickup="<<d.talon<<" discard="<<ch.dead[j]
              <<" gap="<<misere_selection::rank_gaps(twelve&~ch.dead[j],~twelve)<<" safe0="<<ch.safe[j][0]<<" safe1="<<ch.safe[j][1]
              <<" dd_n="<<dd_worlds<<" dd_zero="<<zero<<" dd_tricks="<<sum<<" dd_delta="<<delta<<" dd_down="<<down<<" dd_worst="<<worst
              <<" actual_dd="<<actual[j]<<" vote="<<plays[j][0]<<" score="<<plays[j][1]<<" select_ms="<<ms<<"\n";
        }
    }
    check(eligible==N,"misere eligibility census");
    check(counts.views==std::uint64_t(executed)*30&&counts.swap==std::uint64_t(executed)*5,"public audit census");
    std::cout<<"M_COHORT offers="<<offers<<" eligible="<<eligible<<" shard="<<shard<<" executed="<<executed<<" views="<<counts.views<<" swaps="<<counts.swap<<" distinct="<<counts.distinct<<" contract_swaps="<<swaps<<" keys="<<tables.size()<<"\n";
}
c::Auction auction(int lead){c::Auction a(lead);while(a.turn!=0)a.say(c::pass);a.say(0);while(!a.finished)a.say(c::pass);return a;}
void pickup(unsigned shard){
    // Four fresh uniformly selected initial holdings, six distinct uniform
    // pickup pairs each, fixed convention and lead per hand; independent
    // holdout after selection. No invented bid/pass opponent utility.
    std::mt19937_64 rng(202612051201ULL),pick(202612051202ULL);
    for(unsigned id=0;id<4;++id){
        Mask own=misere_selection::candidate(rng);std::vector<Mask> pairs;
        for(Mask a=~own;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)pairs.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));
        check(pairs.size()==231,"pickup population");std::shuffle(pairs.begin(),pairs.end(),pick);
        if(id%2!=shard)continue;
        int co=id%3;auto cv=static_cast<c::Convention>(co);
        for(unsigned k=0;k<6;++k){
            c::ContractOrderView v{own|pairs[k],auction(id%3),cv};
            auto seed=202612051203ULL+id*231+k,hs=202612051204ULL+id*231+k;
            reset_solver_metrics(true);auto now=std::chrono::steady_clock::now();
            auto old=c::search_order_revision3(v,order_cfg,seed);
            auto old_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-now).count();
            reset_solver_metrics(true);now=std::chrono::steady_clock::now();
            auto h=c::search_order_hybrid_adaptive(v,order_cfg,4,seed);
            auto new_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-now).count();
            auto p=c::paired_scores(v,h.chosen,old.chosen,512,hs);
            auto e=c::evaluate_orders(v,{old.chosen,h.chosen},512,hs);
            check(e.size()==2&&e[0].order==old.chosen&&e[1].order==h.chosen,"order evaluation mapping");
            check(std::abs((e[1].score3-e[0].score3)/512.0-p.mean)<1e-8,"paired holdout accounting");
            std::cout<<"P_CASE id="<<id<<" pair="<<k<<" co="<<co<<" own="<<own<<" pickup="<<pairs[k]<<" old_bid="<<old.chosen.bid<<" new_bid="<<h.chosen.bid
              <<" old_discard="<<old.chosen.discard<<" new_discard="<<h.chosen.discard<<" old_sum3="<<e[0].score3<<" new_sum3="<<e[1].score3
              <<" mean3="<<p.mean<<" down="<<p.negative<<" min3="<<p.minimum<<" n="<<p.n<<" old_dd="<<old.dd_requests<<" new_dd="<<h.requests()
              <<" old_ms="<<old_ms<<" new_ms="<<new_ms<<"\n";
        }
    }
}
// Revisit explicitly stated distributions for 7,J on p53 and contrast
// with model, treating mirror seats as equivalent (p52). Do not assume
// all additional model-positive splits are physically feasible.
std::uint64_t comb(unsigned n,unsigned k){if(k>n)return 0;std::uint64_t x=1;for(unsigned i=1;i<=k;++i)x=x*(n-i+1)/i;return x;}
void source(){
    em::Catch model;
    unsigned own=suit_mask("7J"),u=255u^own,low=suit_mask("89T"),k=std::popcount(u);
    std::uint64_t literal=0,actual=0,extra=0,miss=0,mass=0;
    for(unsigned a=u;;a=(a-1)&u){
        unsigned b=u^a,small=std::popcount(a)<=std::popcount(b)?a:b;
        bool pattern=!(small&~low)&&std::popcount(small)<=2;
        bool caught=model.solve({own,a,b},0);auto w=comb(20-k,10-std::popcount(a));mass+=w;
        literal+=pattern*w;actual+=caught*w;extra+=(!pattern&&caught)*w;miss+=(pattern&&!caught)*w;
        if(pattern!=caught)std::cout<<"SOURCE_DIFF own=7J opp1="<<a<<" opp2="<<b<<" printed_pattern="<<pattern<<" model="<<caught<<" mass="<<w<<"\n";
        if(!a)break;
    }
    check(mass==em::population,"source mass");
    std::cout<<"SOURCE_7J published=20 literal="<<100.0*literal/mass<<" model="<<100.0*actual/mass<<" extra="<<100.0*extra/mass<<" missing="<<100.0*miss/mass<<"\n";
    // p55 gives no additional catching splits for 7,9,Q without discard.
    // Log explicit relaxed-model witnesses, not a purported book error.
    own=suit_mask("79Q");u=255u^own;k=std::popcount(u);
    for(unsigned a=u;;a=(a-1)&u){
        if(!model.solve({own,a,u^a},0)&&model.solve({own,a,u^a},1))
            std::cout<<"SOURCE_SHED_WITNESS own=79Q opp1="<<a<<" opp2="<<(u^a)<<" mass="<<comb(20-k,10-std::popcount(a))<<"\n";
        if(!a)break;
    }
}
void clean(){
    unsigned full=0,overflow=0,unchanged=0;
    for(unsigned streak=0;streak<3;++streak)for(int x=0;x<=10;++x)for(int y=0;y<=10-x;++y){
        c::Raspas r;r.convention=c::Convention::Leningrad;r.tricks={x,y,10-x-y};
        int price=2*(streak+1);
        for(int m=0;m<=2*price+1;++m){
            std::array<int,3> mountain{m,m,m};
            auto base=c::raspas_settlement(r,streak,mountain);
            auto control=rs::settlement_with_clean_profile(r,streak,mountain,rs::LeningradClean::ExistingOneTrick);
            check(base.pool==control.pool&&base.mountain==control.mountain&&base.whists==control.whists,"legacy changed");++unchanged;
            bool need=std::count(r.tricks.begin(),r.tricks.end(),0)>0&&m<2*price;
            try{
                auto a=rs::settlement_with_clean_profile(r,streak,mountain,rs::LeningradClean::HistoricalTwoTricks);
                check(!need,"overflow silently accepted");
                for(int i=0;i<3;++i)check(a.mountain[i]==(r.tricks[i]?price*r.tricks[i]:-2*price)&&a.pool[i]==0,"historical ledger");
                int sum=0;for(int i=0;i<3;++i)sum+=score3(a,i,r.convention);check(sum==0,"zero sum");++full;
            }catch(const std::domain_error&){check(need,"unexpected overflow");++overflow;}
        }
    }
    std::cout<<"C_PROFILE legacy="<<unchanged<<" historical="<<full<<" explicit_overflow="<<overflow<<"\n";
    source();
}
int main(int argc,char** argv){
    check(argc==2,"mode");std::cout<<std::fixed<<std::setprecision(8);std::string m=argv[1];
    if(m=="misere0")misere(0);else if(m=="misere1")misere(1);else if(m=="pickup0")pickup(0);else if(m=="pickup1")pickup(1);else if(m=="clean")clean();else throw std::invalid_argument("mode");
    std::cout<<"ERIK_FOLLOWUP_PASS\n";
}
