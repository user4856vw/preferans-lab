#include "competitive.hpp"
#include "training.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return 8*a+b;}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask own=hand({"SA","SK","SJ","S8","S7","CA","CK","C8","C7","DA"});
const Mask dead=hand({"H8","H7"}),unseen=~(own|dead);
const Mask sp=unseen&255u,cl=unseen&(255u<<24);
constexpr int TARGET=8, SAMPLE_PER_STRATUM=12;
Position make(Mask w,int trump,int leader){Position p;p.hand={own,w,unseen&~w};p.leader=leader;p.declarer=0;p.trump=trump;validate(p);return p;}
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
using Key=std::pair<int,int>;
Key stratum(Mask w){return {std::popcount(w&sp),std::popcount(w&cl)};}
bool extreme(Key k){return k==Key{0,0}||k==Key{3,4};}
struct History {Mask played=0;std::array<Mask,3> by{};int stage=0;bool finished=false;};
// Prescribed actions depend only on public play, own cards, and contract.
// The source describes the 3-0 spade line and the two club branches.
// For 2-1 spades the exact meaning of "except one" is not formalized:
// after the two high spades, stop the constrained prefix.
// On opponent's lead only H/D opening is in the source's stated scope.
int prescribed(const Position& p,const History& h,bool high_club){
    if(h.finished||p.next()!=0||!p.table.empty())return -1;
    auto m=p.hand[0];auto has=[&](const char* s){return bool(m&bit(card(s)));};
    if(p.trump==0){
        if(h.stage==0&&has("SA"))return card("SA");
        if(h.stage==1&&has("SK"))return card("SK");
        if(h.stage==2){
            // After both top spades played, detect a remaining opposing
            // spade from public cards, not the actual opponents' hands.
            if(!(sp&~h.played))return -1;
            Mask clubs=m&(255u<<24);
            if(!clubs)return -1;
            return high_club?std::countr_zero(clubs):31-std::countl_zero(clubs);
        }
    }else{
        if(h.stage==0&&has("CA"))return card("CA");
        // After the first club round, 4-0 iff only one defender has
        // played any club. If it is not yet complete, the actor cannot lead.
        bool four=!(h.by[1]&(255u<<24))||!(h.by[2]&(255u<<24));
        if(h.stage==1){
            if(four&&has("SA"))return card("SA");
            if(!four&&has("CK"))return card("CK");
        }
        if(h.stage==2){
            if(!four&&has("SA"))return card("SA");
            if(four){Mask s=m&255u;if(s)return 31-std::countl_zero(s);}
        }
    }
    return -1;
}
History after(History h,int actor,int move,bool prescribed_lead){
    h.played|=bit(move);h.by[actor]|=bit(move);
    if(prescribed_lead){++h.stage;if(h.stage>=3)h.finished=true;}
    return h;
}
// Perfect-information constrained prefix minimax: all defensive responses
// considered; unspecified declarer choices may use full information.
// This is an upper bound on the worst-case value of any closed policy
// respecting these particular prescribed moves, NOT a closed-play proof.
int prefix(Position p,History h,bool high_club,int alpha,int beta,uint64_t& nodes){
    ++nodes;if(h.finished||!legal(p))return optimized(p);
    int actor=p.next();Mask m=legal(p);
    int force=prescribed(p,h,high_club);
    if(actor==0&&p.table.empty()&&force<0)return optimized(p);
    if(force>=0){check(m&bit(force),"illegal prescribed lead");m=bit(force);}
    // In a heart/diamond opening, take DA if following diamonds, otherwise
    // use lowest legal trump on hearts. Unspecified follow choices remain free.
    if(actor==0&&h.played&&std::popcount(h.played)<3&&!p.table.empty()&&p.trump==0){
        int suit=p.table[0]/8;
        if(suit==2&&(m&bit(card("DA"))))m=bit(card("DA"));
        else if(suit==1&&(m&255u))m=bit(31-std::countl_zero(m&255u));
    }
    int best=actor==0?-1:11;
    for(;m;m&=m-1){int x=std::countr_zero(m);auto [q,g]=play(p,x);
        int v=g+prefix(q,after(h,actor,x,force>=0),high_club,alpha-g,beta-g,nodes);
        if(actor==0){best=std::max(best,v);alpha=std::max(alpha,best);}else{best=std::min(best,v);beta=std::min(beta,best);}
        if(alpha>=beta)break;
    }return best;
}
struct PResult{int dd=0,safe=0,high=0;uint64_t nodes=0;};
PResult own_prefix(Position p){PResult r;r.dd=optimized(p);r.safe=prefix(p,{},false,-1,11,r.nodes);r.high=p.trump==0?prefix(p,{},true,-1,11,r.nodes):r.safe;
    check(r.safe<=r.dd&&r.high<=r.dd,"constraint improved DD");return r;}
PResult enemy_prefix(Position p){PResult r;r.dd=11;r.safe=11;r.high=11;Mask m=legal(p)&(255u<<8|255u<<16);
    if(!m)return {-1,-1,-1,0};
    for(;m;m&=m-1){int x=std::countr_zero(m);auto [q,g]=play(p,x);auto h=after({},p.next(),x,false);
        r.dd=std::min(r.dd,g+optimized(q));r.safe=std::min(r.safe,g+prefix(q,h,false,-1,11,r.nodes));
        r.high=std::min(r.high,g+prefix(q,h,true,-1,11,r.nodes));}
    check(r.safe<=r.dd&&r.high<=r.dd,"enemy constraint improved DD");return r;}
// Actor-local full-play diagnostic. Public history and remaining capacities
// are sufficient to sample all legitimate worlds. No truth enters selector.
// Deterministic seed depends only on public cards and decision index.
struct Pub{int leader=0;std::vector<int> table;std::array<int,3> remaining{10,10,10};std::array<Mask,3> forbidden{};Mask available=~Mask(0);};
InformationSet actor_view(const Pub& pub,int actor,Mask own_cards,Mask known_dead,int trump){
    check(actor==(pub.leader+int(pub.table.size()))%3&&(actor==0||!known_dead),"actor view");
    InformationSet x;x.observer=actor;x.leader=pub.leader;x.declarer=0;x.trump=trump;x.own=own_cards;x.unseen=pub.available&~(own_cards|known_dead);x.remaining=pub.remaining;x.table=pub.table;x.forbidden=pub.forbidden;
    return x;
}
int select_public(const InformationSet& x,int taken,uint64_t seed,bool risk){
    auto z=world_estimates(x,8,seed,taken,true);
    if(!risk||x.observer!=0)return select_move(x,z.estimates,DecisionPolicy::Mean,taken);
    // Lexicographic contract success then mean tricks; explicit criterion.
    auto score=[](const TrainingEstimate& a){int n=0,v=0;for(int t=0;t<=10;++t){if(t>=TARGET)n+=a.histogram[t];v+=t*a.histogram[t];}return std::pair{n,v};};
    auto best=z.estimates.front();for(auto a:z.estimates)if(score(a)>score(best))best=a;return best.card;
}
struct Game{int tricks=0;std::vector<int> path;};
Game closed_game(Position p,uint64_t seed,int policy){
    Pub pub;pub.leader=p.leader;History h;Game r;std::mt19937_64 rng(seed);
    for(int k=0;k<30;++k){int actor=p.next();Mask m=legal(p);check(m,"no legal");auto s=rng();int x=-1;
        if(policy==2)x=prescribed(p,h,false);
        if(actor==0&&p.table.empty()&&x<0&&policy==2)h.finished=true;
        bool forced=x>=0;
        if(x<0&&std::has_single_bit(m))x=std::countr_zero(m);
        if(x<0){auto info=actor_view(pub,actor,p.hand[actor],actor==0?dead:0,p.trump);
            x=select_public(info,r.tricks,s,policy!=0);}
        check(m&bit(x),"closed policy illegal");
        if(!pub.table.empty()&&x/8!=pub.table[0]/8){pub.forbidden[actor]|=Mask(255)<<(8*(pub.table[0]/8));if(x/8!=p.trump)pub.forbidden[actor]|=Mask(255)<<(8*p.trump);}
        h=after(h,actor,x,forced);auto [q,g]=play(p,x);r.tricks+=g;r.path.push_back(x);pub.available&=~bit(x);--pub.remaining[actor];pub.leader=q.leader;pub.table=q.table;p=q;
    }return r;
}
int score3(const c::Ledger& l,int co){return 10*((co==2?2:1)*(2*l.pool[0]-l.pool[1]-l.pool[2])+l.mountain[1]+l.mountain[2]-2*l.mountain[0])+3*(l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0]);}
int value(int trump,int tricks,int co){return score3(c::settlement(0,c::rank(8,trump),2,{tricks,10-tricks,0},true,static_cast<c::Convention>(co)),co);}
int main(){
    check(std::popcount(own)==10&&std::popcount(dead)==2&&!(own&dead)&&std::popcount(unseen)==20&&std::popcount(sp)==3&&std::popcount(cl)==4,"inventory");
    std::vector<int> cards;for(int i=0;i<32;++i)if(unseen&bit(i))cards.push_back(i);
    std::map<Key,std::vector<Mask>> groups;
    for(unsigned a=0;a<(1u<<20);++a)if(std::popcount(a)==10){Mask w=0;for(int i=0;i<20;++i)if(a&(1u<<i))w|=bit(cards[i]);groups[stratum(w)].push_back(w);}
    size_t total=0,ext=0;for(auto& [k,v]:groups){total+=v.size();if(extreme(k))ext+=v.size();}
    check(groups.size()==20&&total==184756&&ext==572,"population");
    auto witness=hand({"SQ","ST","S9","CQ","CJ","CT","C9","HA","HK","HQ"});
    for(int m:{0,3})for(int l=0;l<3;++l){auto p=make(witness,m,l);int a=optimized(p),b=optimized_uncached(p);check(a==b&&a==(m==0?7:6),"extreme fixture");std::cout<<"WITNESS ["<<m<<","<<l<<","<<a<<"]"<<std::endl;}
    std::mt19937_64 rng(20261204040401ULL);
    for(auto& [k,v]:groups){
        std::shuffle(v.begin(),v.end(),rng);
        size_t n=extreme(k)?v.size():std::min(v.size(),size_t(SAMPLE_PER_STRATUM));
        std::cout<<"STRATUM {\"s\":"<<k.first<<",\"c\":"<<k.second<<",\"population\":"<<v.size()<<",\"n\":"<<n<<"}"<<std::endl;
        for(size_t i=0;i<n;++i){Mask w=v[i];auto seed=rng();std::array<int,6> dd{};
            for(int m:{0,3})for(int l=0;l<3;++l){auto p=make(w,m,l);int q=optimized(p);dd[(m==3?3:0)+l]=q;
                // Cross-check one prespecified draw in each stratum.
                if(i==0)check(q==optimized_uncached(p),"cached/uncached mismatch");}
            std::cout<<"CASE {\"s\":"<<k.first<<",\"c\":"<<k.second<<",\"west\":"<<w<<",\"dd\":";arr(dd);
            // Prefix and actual closed-play pilot on first two draws in each
            // stratum, chosen before evaluating any outcome; all strata.
            if(i<2){
                auto a=own_prefix(make(w,0,0)),b=own_prefix(make(w,3,0)),e1=enemy_prefix(make(w,0,1)),e2=enemy_prefix(make(w,0,2));
                std::cout<<",\"prefix\":[";
                bool first=true;for(auto p:{a,b,e1,e2}){if(!first)std::cout<<",";first=false;std::cout<<"["<<p.dd<<","<<p.safe<<","<<p.high<<","<<p.nodes<<"]";}std::cout<<"]";
                std::cout<<",\"games\":[";
                first=true;for(int m:{0,3})for(int policy=0;policy<3;++policy){auto r=closed_game(make(w,m,0),seed,policy);if(!first)std::cout<<",";first=false;std::cout<<"{\"mode\":"<<m<<",\"policy\":"<<policy<<",\"tricks\":"<<r.tricks<<",\"path\":";arr(r.path);std::cout<<"}";}std::cout<<"]";
            }
            std::cout<<"}"<<std::endl;
        }
    }
    std::cout<<"SCORE_TABLE [";
    bool f=true;for(int co=0;co<3;++co)for(int t=0;t<=10;++t){if(!f)std::cout<<",";f=false;std::cout<<"["<<co<<","<<t<<","<<value(0,t,co)<<"]";}std::cout<<"]"<<std::endl;
}
