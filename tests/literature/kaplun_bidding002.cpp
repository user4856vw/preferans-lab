#include "competitive.hpp"
#include "training.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return 8*a+b;}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask first=hand({"SA","S9","S7","CK","C8","DK","DT","HQ","HT","H8"});
const Mask second=hand({"SJ","S8","CA","CJ","DQ","D8","D7","HJ","H9","H7"});
const Mask third=hand({"SK","SQ","ST","CQ","CT","C9","C7","DA","HA","HK"});
const Mask dead=hand({"DJ","D9"});
std::vector<Mask> pairs(Mask h){std::vector<Mask> v;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)v.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));return v;}
Position position(Mask f,Mask d){Position p;p.hand={f,second,~(f|second|d)};p.leader=0;p.declarer=2;p.trump=3;validate(p);return p;}
Mask choose_pair(Mask h,std::mt19937_64& rng){auto v=pairs(h);return v[std::uniform_int_distribution<size_t>(0,v.size()-1)(rng)];}
struct Public {int leader=0;std::vector<int> table;std::array<int,3> remaining{10,10,10};std::array<Mask,3> forbidden{};Mask available=~Mask{0};};
// No full deal accepted. Only the acting hand, public state, legally visible
// defenders, and declarer's OWN discard (zero for every defender).
InformationSet view(const Public& pub,int actor,Mask own,Mask talon,Mask own_dead,bool open,const std::array<Mask,3>& visible){
    check(actor==(pub.leader+int(pub.table.size()))%3,"actor");
    check(actor==2||!own_dead,"defender received discard");
    check(!visible[2]&&(open||(!visible[0]&&!visible[1])),"illegal exposure");
    InformationSet x;x.observer=actor;x.leader=pub.leader;x.declarer=2;x.trump=3;x.own=own;x.unseen=pub.available&~(own|own_dead);x.remaining=pub.remaining;x.table=pub.table;x.forbidden=pub.forbidden;
    for(int s=0;s<2;++s)x.forbidden[s]|=talon;
    if(open)for(int s=0;s<2;++s){check(std::popcount(visible[s])==pub.remaining[s],"visible size");if(s==actor)check(visible[s]==own,"own visibility");else{check(!(visible[s]&~x.unseen),"visible unseen mismatch");x.forbidden[s]|=~visible[s];}}
    return x;
}
InformationSet actor_view(const Public& pub,const Position& truth,Mask talon,Mask d,bool open){
    int actor=truth.next();std::array<Mask,3> shown{};
    if(open){shown[0]=truth.hand[0];shown[1]=truth.hand[1];}
    return view(pub,actor,truth.hand[actor],talon,actor==2?d:0,open,shown);
}
bool equal(const InformationSet& a,const InformationSet& b){return a.observer==b.observer&&a.leader==b.leader&&a.declarer==b.declarer&&a.trump==b.trump&&a.misere==b.misere&&a.own==b.own&&a.unseen==b.unseen&&a.remaining==b.remaining&&a.forbidden==b.forbidden&&a.table==b.table;}
void boundary(const Position& p,Mask talon,Mask d){
    Public pub;
    auto x=actor_view(pub,p,talon,d,false),y=actor_view(pub,p,talon,d,true);
    PreparedSampler sx(x),sy(y);
    check(sy.world_count()<=66&&sy.world_count()>0&&sx.world_count()>=sy.world_count(),"support");
    auto swap=p;Mask a=swap.hand[1]&~talon,b=swap.hand[2]&~talon;
    Mask aa=bit(std::countr_zero(a)),bb=bit(std::countr_zero(b));swap.hand[1]^=aa|bb;swap.hand[2]^=aa|bb;
    check(equal(x,actor_view(pub,swap,talon,d,false)),"closed hidden swap leak");
    // Open defender sees both defenders, not the split of the declarer's
    // twelve into ten remaining and two discarded.
    swap=p;aa=bit(std::countr_zero(swap.hand[2]));bb=bit(std::countr_zero(d));swap.hand[2]^=aa|bb;
    check(equal(y,actor_view(pub,swap,talon,d^aa^bb,true)),"open discard swap leak");
    for(uint64_t j=0;j<sy.world_count();++j){auto w=sy.at(j);check(w.hand[0]==p.hand[0]&&w.hand[1]==p.hand[1],"exposure support");}
}
struct Result{std::array<int,3> tricks{};int lead=-1;std::vector<int> path;};
Result game(Position p,Mask d,Mask talon,bool open,unsigned budget,uint64_t seed){
    Public pub;Result r;std::mt19937_64 rng(seed);
    for(int k=0;k<30;++k){
        int who=p.next();Mask m=legal(p);check(m!=0,"empty legal");auto s=rng();int move;
        if(std::has_single_bit(m))move=std::countr_zero(m);
        else{auto x=actor_view(pub,p,talon,d,open);auto z=world_estimates(x,budget,s,r.tricks[2],true);move=select_move(x,z.estimates,DecisionPolicy::Mean,r.tricks[2]);}
        check(m&bit(move),"illegal choice");if(k==0)r.lead=move;r.path.push_back(move);
        if(!pub.table.empty()&&move/8!=pub.table[0]/8){pub.forbidden[who]|=Mask{255}<<(8*(pub.table[0]/8));if(move/8!=3)pub.forbidden[who]|=Mask{255}<<24;}
        auto q=play(p,move).first;if(pub.table.size()==2)++r.tricks[q.leader];
        pub.available&=~bit(move);--pub.remaining[who];pub.leader=q.leader;pub.table=q.table;p=q;
    }
    check(r.tricks[0]+r.tricks[1]+r.tricks[2]==10,"trick sum");return r;
}
// All scores in twelfths of a whist: exact denominator 3 or 4.
std::array<int,4> score(std::array<int,3> tr,bool open,int conv,bool four){
    auto l=c::settlement(2,6,open?1:3,tr,true,static_cast<c::Convention>(conv));
    int n=four?4:3,mult=conv==2?2:1,scale=12/n,sp=0,sm=0;
    for(int i=0;i<3;++i){sp+=l.pool[i]*mult;sm+=l.mountain[i];}
    std::array<int,4> s{};for(int i=0;i<n;++i){int p=i<3?l.pool[i]*mult:0,m=i<3?l.mountain[i]:0;s[i]=10*scale*(n*p-sp+sm-n*m);
        if(i<3)for(int j=0;j<3;++j)s[i]+=12*(l.whists[i][j]-l.whists[j][i]);}
    if(four){check(conv==2,"four-player model only doubled");int consolation=8*std::max(0,7-tr[2]);s[3]+=12*consolation;s[2]-=12*consolation;}
    check(s[0]+s[1]+s[2]+s[3]==0,"score not zero sum");return s;
}
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
void pair_run(int cohort,int i,Position p,Mask d,Mask talon,unsigned budget,uint64_t seed){
    auto cl=game(p,d,talon,false,budget,seed),op=game(p,d,talon,true,budget,seed);
    std::cout<<"PAIR {\"cohort\":"<<cohort<<",\"id\":"<<i<<",\"budget\":"<<budget<<",\"first\":"<<p.hand[0]<<",\"third\":"<<p.hand[2]<<",\"dead\":"<<d<<",\"talon\":"<<talon<<",\"seed\":"<<seed<<",\"closed\":";arr(cl.tricks);std::cout<<",\"open\":";arr(op.tricks);std::cout<<",\"leads\":["<<cl.lead<<","<<op.lead<<"],\"closed_path\":";arr(cl.path);std::cout<<",\"open_path\":";arr(op.path);
    std::cout<<",\"delta12\":[";for(int c=0;c<4;++c){if(c)std::cout<<",";auto a=score(cl.tricks,false,std::min(c,2),c==3),b=score(op.tricks,true,std::min(c,2),c==3);for(int j=0;j<4;++j)b[j]-=a[j];arr(b);}std::cout<<"]}"<<std::endl;
}
int main(){
    check((first|second|third|dead)==~Mask{0}&&std::popcount(first)==10&&std::popcount(second)==10&&std::popcount(third)==10&&std::popcount(dead)==2,"inventory");
    auto p=position(first,dead);check(p.hand[2]==third,"historical hand");
    check(c::rank(7,3)==6,"bid rank");c::Auction auction(0,c::rank(7,0));auction.say(-1);auction.say(-1);auction.say(c::rank(7,0));check(auction.finished&&auction.owner==2&&auction.contract_allowed(6),"mandatory auction");
    auto moves=evaluate(p),uncached=evaluate_uncached(p);check(moves.size()==10&&uncached.size()==10,"root size");
    std::cout<<"ROOT [";bool f=true;for(auto m:moves){auto it=std::find_if(uncached.begin(),uncached.end(),[&](Move z){return z.card==m.card;});check(it!=uncached.end()&&it->tricks==m.tricks,"root evaluator mismatch");check(m.tricks==((m.card==card("S9")||m.card==card("S7"))?6:7),"root prediction");if(!f)std::cout<<",";f=false;std::cout<<"["<<m.card<<","<<m.tricks<<"]";}std::cout<<"]"<<std::endl;
    auto q=p;int taken=0;std::vector<int> path;for(auto s:{"SA","S8","ST","S9","SJ","SK","CT","C8","CJ","H7","HA","H8","C9","CK","CA","H9"}){
        int id=card(s);check(legal(q)&bit(id),"historical illegal");auto [next,g]=play(q,id);q=next;taken+=g;path.push_back(id);std::cout<<"REPLAY ["<<path.size()<<","<<id<<","<<taken+optimized(q)<<"]"<<std::endl;}
    auto actual=score({1,2,7},false,2,true),hyp=score({2,2,6},true,2,true);
    check(actual==std::array<int,4>{-144,-48,432,-240}&&hyp==std::array<int,4>{528,528,-1392,336},"four-player historical score");
    std::cout<<"SCORE_FIXTURE [";arr(actual);std::cout<<",";arr(hyp);std::cout<<"]"<<std::endl;
    std::mt19937_64 rng(202612040202ULL);
    int id=0;for(Mask t:pairs(third|dead)){boundary(p,t,dead);auto s=rng();for(unsigned budget:{8u,24u})pair_run(0,id,p,dead,t,budget,s);++id;}check(id==66,"historical talons");
    id=0;for(Mask d:pairs(~(first|second))){auto w=position(first,d);Mask t=choose_pair(w.hand[2]|d,rng);boundary(w,t,d);auto s=rng();for(unsigned budget:{8u,24u})pair_run(1,id,w,d,t,budget,s);++id;}check(id==66,"fixed defenders worlds");
    std::vector<int> cards;for(int i=0;i<32;++i)if(!(second&bit(i)))cards.push_back(i);
    // Synthetic post-discard 7C cohort: not an auction-conditioned posterior.
    // Strength threshold is existing provisional seven-level threshold,
    // applied to post-discard cards solely as an explicitly labelled filter.
    int n=0,attempt=0;while(n<128){++attempt;check(attempt<100000,"cohort rejection limit");std::shuffle(cards.begin(),cards.end(),rng);Mask f=0;for(int j=0;j<10;++j)f|=bit(cards[j]);Mask d=bit(cards[10])|bit(cards[11]);auto w=position(f,d);
        if(std::popcount(w.hand[2]& (Mask(255)<<24))<3||c::strength(w.hand[2],3)<23)continue;
        Mask t=choose_pair(w.hand[2]|d,rng);boundary(w,t,d);auto s=rng();for(unsigned budget:{8u,24u})pair_run(2,n,w,d,t,budget,s);++n;
    }std::cout<<"META {\"attempts\":"<<attempt<<",\"accepted\":128,\"historical_talons\":66,\"fixed_defender_worlds\":66}"<<std::endl;
}
