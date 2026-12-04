#define main bidding001_original_main
#include "kaplun_bidding001.cpp"
#undef main
#include "training.hpp"
#include <tuple>
const Mask hero=hand({"SA","SQ","S9","CA","CT","C9","DK","DT","HQ","HT"});
const Mask hfirst=hand({"SJ","S8","CK","C8","C7","DA","D9","HK","HJ","H9"});
const Mask hsecond=hand({"SK","S7","CQ","CJ","DQ","D8","D7","HA","H8","H7"});
const Mask ht=hand({"ST","DJ"}), hd=hand({"HQ","HT"});
TableDeal deal(Mask t,Mask f,int leader=0){TableDeal d;d.leader=leader;d.talon=t;d.hands={f,~(hero|t|f),hero};check(!(f&(hero|t))&&!(hero&t)&&std::popcount(f)==10&&std::popcount(d.hands[1])==10&&std::popcount(t)==2,"inventory");return d;}
int hero_score(const c::Ledger& l,int co){int mul=co==2?2:1;return 10*(mul*(2*l.pool[2]-l.pool[0]-l.pool[1])+l.mountain[0]+l.mountain[1]-2*l.mountain[2])+3*(l.whists[2][0]+l.whists[2][1]-l.whists[0][2]-l.whists[1][2]);}
int contract_value(int mode,int t,int co){return hero_score(c::settlement(2,c::rank(6,mode),2,{0,10-t,t},true,static_cast<c::Convention>(co)),co);}
struct BidPlan{int mode=0;Mask dead=0;int utility=-1000000;};
using Plans=std::array<std::array<BidPlan,3>,2>;
Plans select_plan(Mask t,const std::vector<Mask>& training){
    Plans p{};
    for(int m=0;m<5;++m)for(Mask d:pairs(hero|t)){
        std::array<int,3> sum{};
        for(Mask f:training){int tr=optimized(c::contract(deal(t,f),2,c::rank(6,m),d));for(int co=0;co<3;++co)sum[co]+=contract_value(m,tr,co);}
        for(int co=0;co<3;++co)for(int policy=0;policy<2;++policy)if((policy||m==0)&&sum[co]>p[policy][co].utility)p[policy][co]={m,d,sum[co]};
    }return p;
}
// Selection input is own cards, legally required suit and public cards in trick.
// No opponent cards, unrevealed talon, or full Raspas object enter policy.
int rmove(Mask own,int led,const std::vector<int>& table,int policy,std::mt19937_64& rng){
    Mask m=led<0?own:own&(Mask(255)<<(8*led));if(!m)m=own;
    int winner=-1;for(int x:table)if(x/8==led&&(winner<0||x<winner))winner=x;
    std::vector<int> best;int qmax=-1000;
    for(;m;m&=m-1){int x=std::countr_zero(m);bool loses=led>=0&&(x/8!=led||(winner>=0&&x>winner));int q=loses?100+7-x%8:x%8;
        // Alternative: when leading, prefer the shortest suit among
        // equally low cards; no arbitrary threshold or hidden information.
        if(policy==2&&led<0)q=4*q+(3-std::min(3,std::popcount(own&(Mask(255)<<(8*(x/8))))));
        if(q>qmax){best.clear();qmax=q;}if(q==qmax)best.push_back(x);
    }
    check(!best.empty(),"no raspas move");
    return policy==0?best.front():best[std::uniform_int_distribution<size_t>(0,best.size()-1)(rng)];
}
struct RResult{std::array<int,3> tricks{};int score=0;std::vector<int> path;};
c::Raspas rstart(TableDeal d,int co,bool reverse){
    auto a=pairs(d.talon);check(a.size()==1,"talon");
    int lo=std::countr_zero(d.talon),hi=std::countr_zero(d.talon&~bit(lo));
    d.own_order.resize(12);d.own_order[10]=reverse?hi:lo;d.own_order[11]=reverse?lo:hi;
    return c::raspas(d,static_cast<c::Convention>(co));
}
RResult raspas_game(TableDeal d,int co,bool reverse,int policy,uint64_t seed){
    auto r=rstart(d,co,reverse);std::mt19937_64 rng(seed);RResult out;
    while(r.played<30){int who=r.p.next(),led=c::led_suit(r);
        int x=rmove(r.p.hand[who],led,r.p.table,policy,rng);check(c::legal_raspas(r)&bit(x),"raspas choice");
        out.path.push_back(x);c::play_raspas(r,x);}
    out.tricks=r.tricks;out.score=hero_score(c::raspas_settlement(r),co);return out;
}
// Actor-local contract policy. The environment projects only legitimate
// information. In this fixed one-whister scenario both defenders are exposed.
struct Pub{int leader=0;std::vector<int> table;std::array<int,3> remaining{10,10,10};std::array<Mask,3> forbidden{};Mask available=~Mask(0);};
InformationSet view(const Pub& pub,int actor,Mask own_cards,Mask talon,Mask own_dead,int trump,const std::array<Mask,3>& visible){
    check(actor==(pub.leader+int(pub.table.size()))%3&&(actor==2||!own_dead)&&!visible[2],"view boundary");
    InformationSet x;x.observer=actor;x.leader=pub.leader;x.declarer=2;x.trump=trump;x.own=own_cards;x.unseen=pub.available&~(own_cards|own_dead);x.remaining=pub.remaining;x.table=pub.table;x.forbidden=pub.forbidden;
    for(int s=0;s<2;++s){x.forbidden[s]|=talon;check(std::popcount(visible[s])==pub.remaining[s],"visible size");if(s==actor)check(visible[s]==own_cards,"own visibility");else{check(!(visible[s]&~x.unseen),"visible unseen mismatch");x.forbidden[s]|=~visible[s];}}
    return x;
}
int open_game(const TableDeal& d,BidPlan plan,uint64_t seed){
    auto p=c::contract(d,2,c::rank(6,plan.mode),plan.dead);
    Pub pub;pub.leader=d.leader;std::mt19937_64 rng(seed);int taken=0;
    for(int k=0;k<30;++k){int actor=p.next();auto legal_cards=legal(p);check(legal_cards,"empty legal");
        int x;auto s=rng();
        if(std::has_single_bit(legal_cards))x=std::countr_zero(legal_cards);
        else{auto info=view(pub,actor,p.hand[actor],d.talon,actor==2?plan.dead:0,plan.mode,{p.hand[0],p.hand[1],0});
            auto z=world_estimates(info,66,s,taken,true);check(z.exact&&z.worlds<=66,"open support");
            x=select_move(info,z.estimates,DecisionPolicy::Mean,taken);}
        check(legal_cards&bit(x),"illegal contract choice");
        if(!pub.table.empty()&&x/8!=pub.table[0]/8){pub.forbidden[actor]|=Mask(255)<<(8*(pub.table[0]/8));if(plan.mode<4&&x/8!=plan.mode)pub.forbidden[actor]|=Mask(255)<<(8*plan.mode);}
        auto [q,g]=play(p,x);taken+=g;pub.available&=~bit(x);--pub.remaining[actor];pub.leader=q.leader;pub.table=q.table;p=q;
    }return taken;
}
template<class T> void arr(const T& a){std::cout<<"[";bool first=true;for(auto v:a){if(!first)std::cout<<",";first=false;std::cout<<v;}std::cout<<"]";}
void historical(){
    auto d=deal(ht,hfirst);check(d.hands[1]==hsecond,"historical inventory");
    auto a=c::replay_auction(0,{-1,-1});check(a.turn==2&&a.allowed(0)&&a.allowed(-1),"auction");
    auto pa=a;pa.say(-1);check(pa.finished&&pa.owner==-1,"all pass");a.say(0);check(a.finished&&a.owner==2,"bid");
    auto p=c::contract(d,2,0,hd);auto moves=evaluate(p),u=evaluate_uncached(p);
    check(moves.size()==10&&u.size()==10,"root size");
    for(auto m:moves){auto it=std::find_if(u.begin(),u.end(),[&](Move z){return z.card==m.card;});
        check(it!=u.end()&&it->tricks==m.tricks,"root mismatch");
        check(m.tricks==((m.card/8==0||m.card/8==2)?6:5),"root prediction");
        std::cout<<"ROOT ["<<m.card<<","<<m.tricks<<"]"<<std::endl;}
    int taken=0;for(auto s:{"HK","H7","S9","CA","C7","CJ"}){auto [q,g]=play(p,card(s));p=q;taken+=g;std::cout<<"REPLAY ["<<card(s)<<","<<taken+optimized(p)<<"]"<<std::endl;}
    for(int m=0;m<5;++m){int best=-1,n=0;std::vector<Mask> ds;
        for(auto dead:pairs(hero|ht)){auto q=c::contract(d,2,c::rank(6,m),dead);int v=optimized(q);check(v==optimized_uncached(q),"discard evaluator mismatch");n+=v>=6;
            if(v>best){best=v;ds.clear();}if(v==best)ds.push_back(dead);}
        std::cout<<"FIXTURE {\"mode\":"<<m<<",\"max\":"<<best<<",\"making_discards\":"<<n<<",\"best\":";arr(ds);std::cout<<"}"<<std::endl;}
    // Recorded legal six-trick witness: cards indexed by seat; replay in
    // actual chronological order as determined by convention.
    const char* rows[10][3]={{"S8","S7","S9"},{"D9","D8","DT"},{"C7","CJ","CT"},{"H9","H7","HT"},{"C8","CQ","C9"},{"DA","D7","DK"},{"SJ","SK","SQ"},{"HJ","H8","HQ"},{"HK","HA","SA"},{"CK","DQ","CA"}};
    auto r=rstart(d,2,false);
    for(auto& row:rows)for(int j=0;j<3;++j){int x=card(row[r.p.next()]);check(c::legal_raspas(r)&bit(x),"witness illegal");c::play_raspas(r,x);}
    check(r.tricks==std::array<int,3>{1,3,6},"witness count");
    std::cout<<"WITNESS ";arr(r.tricks);std::cout<<std::endl;
    std::cout<<"FINANCE {\"contract_thirds\":"<<contract_value(0,5,2)<<",\"raspas_thirds\":[";for(int t=3;t<=6;++t){if(t>3)std::cout<<",";std::cout<<20*(10-3*t);}std::cout<<"]}"<<std::endl;
    for(int co=0;co<3;++co)for(int leader=0;leader<3;++leader)for(int rev=0;rev<2;++rev)for(int pol=0;pol<3;++pol)for(int j=0;j<(pol?32:1);++j){auto q=d;q.leader=leader;auto a=raspas_game(q,co,rev,pol,202612040404ULL+j);
        std::cout<<"HIST_R {\"conv\":"<<co<<",\"leader\":"<<leader<<",\"reverse\":"<<rev<<",\"policy\":"<<pol<<",\"rep\":"<<j<<",\"tricks\":";arr(a.tricks);std::cout<<",\"score\":"<<a.score<<"}"<<std::endl;}
}
Mask draw_first(Mask t,std::mt19937_64& rng,std::set<Mask>& seen){std::vector<int> v;for(int i=0;i<32;++i)if(!(bit(i)&(t|hero)))v.push_back(i);for(;;){std::shuffle(v.begin(),v.end(),rng);Mask f=0;for(int j=0;j<10;++j)f|=bit(v[j]);if(seen.insert(f).second)return f;}}
int main(){
    historical();
    std::mt19937_64 train_rng(202612040405ULL),test_rng(202612040406ULL),play_rng(202612040407ULL);
    auto ts=pairs(~hero);check(ts.size()==231,"talons");
    for(Mask t:ts){std::set<Mask> seen;std::vector<Mask> training;for(int i=0;i<4;++i)training.push_back(draw_first(t,train_rng,seen));auto plans=select_plan(t,training);
        std::cout<<"PLAN {\"talon\":"<<t<<",\"training\":";arr(training);std::cout<<",\"choices\":[";
        for(int pol=0;pol<2;++pol){if(pol)std::cout<<",";std::cout<<"[";for(int co=0;co<3;++co){if(co)std::cout<<",";auto p=plans[pol][co];std::cout<<"["<<p.mode<<","<<p.dead<<","<<p.utility<<"]";}std::cout<<"]";}std::cout<<"]}"<<std::endl;
        for(int j=0;j<4;++j){Mask f=draw_first(t,test_rng,seen);auto d=deal(t,f);auto seed=play_rng();
            c::Auction a(0);bool p0=c::bid_bot(a,d.hands[0])==-1;a.say(-1);bool p1=c::bid_bot(a,d.hands[1])==-1;
            // Each deal's talon order randomized, independent of the cards.
            bool rev=seed&1;std::cout<<"TEST {\"talon\":"<<t<<",\"first\":"<<f<<",\"seed\":"<<seed<<",\"reverse\":"<<rev<<",\"both_pass_proxy\":"<<(p0&&p1)<<",\"conventions\":[";
            for(int co=0;co<3;++co){if(co)std::cout<<",";std::cout<<"{\"conv\":"<<co<<",\"raspas\":[";
                for(int pol=0;pol<3;++pol){if(pol)std::cout<<",";std::cout<<"[";for(int leader=0;leader<3;++leader){if(leader)std::cout<<",";auto q=d;q.leader=leader;auto r=raspas_game(q,co,rev,pol,seed);std::cout<<"["<<r.tricks[2]<<","<<r.score<<"]";}std::cout<<"]";}
                std::cout<<"],\"bid\":[";
                for(int pol=0;pol<2;++pol){if(pol)std::cout<<",";auto p=plans[pol][co];int dd=optimized(c::contract(d,2,c::rank(6,p.mode),p.dead));int op=open_game(d,p,seed);
                    std::cout<<"["<<dd<<","<<contract_value(p.mode,dd,co)<<","<<op<<","<<contract_value(p.mode,op,co)<<"]";}
                std::cout<<"]}";}
            std::cout<<"]}"<<std::endl;
        }
    }
}
