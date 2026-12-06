// AK-B-014 p.187: individual whist accounting; deterministic DD tie paths are not equilibria.
#include "competitive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return int(8*a+b);}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask first=hand({"SK","S8","HT","H8","H7","DQ","DT","D8","CA","C7"});
const Mask second=hand({"S9","S7","HA","HK","HQ","HJ","H9","DA","D7","CQ"});
const Mask third=hand({"SA","SQ","SJ","ST","D9","CK","CJ","CT","C9","C8"});
const Mask talon=hand({"DJ","DK"});
const Mask spades=255u,hearts=255u<<8,diamonds=255u<<16;
template<class T> void arr(const T& a){std::cout<<"[";bool f=true;for(auto v:a){if(!f)std::cout<<",";f=false;std::cout<<v;}std::cout<<"]";}
std::vector<Mask> pairs(Mask h){std::vector<Mask> v;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)v.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));return v;}
TableDeal make(Mask t,Mask f,Mask s){TableDeal d;d.leader=0;d.talon=t;d.hands={f,s,~(t|f|s)};check(std::popcount(t)==2&&std::popcount(f)==10&&std::popcount(s)==10&&std::popcount(d.hands[2])==10&&!(f&s)&&!(t&(f|s)),"inventory");return d;}
int score3(const c::Ledger& l,int i,int co){int a=(i+1)%3,b=(i+2)%3;return 10*((co==2?2:1)*(2*l.pool[i]-l.pool[a]-l.pool[b])+l.mountain[a]+l.mountain[b]-2*l.mountain[i])+3*(l.whists[i][a]+l.whists[i][b]-l.whists[a][i]-l.whists[b][i]);}
c::Ledger ledger(int dec,int mode,std::array<int,3> n,int co=2){return c::settlement(dec,c::rank(7,mode),7u^(1u<<dec),n,true,static_cast<c::Convention>(co));}
struct State{Position p;std::array<int,3> n{};};
State step(State s,int x){check(legal(s.p)&bit(x),"illegal path");auto [q,g]=play(s.p,x);s.p=q;if(q.table.empty())++s.n[q.leader];return s;}
int value(State s){return s.n[s.p.declarer]+optimized(s.p);}
bool terminal(State s){return !(s.p.hand[0]|s.p.hand[1]|s.p.hand[2]);}
// Enumerate a legal completion for the published aggregate; not necessarily DD optimal.
bool witness(State s,std::vector<int>& path,uint64_t& nodes){
 if(++nodes>100000)return false;constexpr std::array<int,3> goal{1,1,8};
 for(int j=0;j<3;++j)if(s.n[j]>goal[j])return false;
 if(terminal(s))return s.n==goal;
 for(Mask m=legal(s.p);m;m&=m-1){int x=std::countr_zero(m);path.push_back(x);if(witness(step(s,x),path,nodes))return true;path.pop_back();if(nodes>100000)break;}return false;
}
// Fixed deterministic tie order among DD-optimal moves. Different tie orders
// can change the split. These are witnesses, NOT extrema or strategic equilibria.
std::array<int,3> ddpath(State s,bool reverse){
 int v=value(s);while(!terminal(s)){Mask m=legal(s.p);bool found=false;
 while(m){int x=reverse?31-std::countl_zero(m):std::countr_zero(m);m&=~bit(x);auto q=step(s,x);if(value(q)==v){s=q;found=true;break;}}
 check(found,"DD principal path");}
 check(s.n[s.p.declarer]==v&&std::accumulate(s.n.begin(),s.n.end(),0)==10,"DD path totals");return s.n;
}
std::vector<int> leads(Mask h){std::vector<int> a;for(Mask m=h;m;m&=m-1)a.push_back(std::countr_zero(m));return a;}
Mask draw(Mask pool,int n,std::mt19937_64& rng){auto a=leads(pool);Mask h=0;for(int j=0;j<n;++j){std::uniform_int_distribution<int> p(j,int(a.size())-1);std::swap(a[j],a[p(rng)]);h|=bit(a[j]);}return h;}
void historical(){
 auto d=make(talon,first,second);check(d.hands[2]==third,"source inventory");
 c::Auction a(0);a.say(-1);a.say(0);for(int x=1;x<=5;++x){a.say(x);a.say(x);}a.say(6);
 auto cont=a;a.say(-1);check(a.finished&&a.owner==2&&a.contract_allowed(c::rank(7,3)),"source auction");
 cont.say(6);cont.say(7);cont.say(7);cont.say(8);cont.say(8);cont.say(-1);check(cont.finished&&cont.owner==1&&cont.contract_allowed(c::rank(7,1)),"continued red auction legal witness");
 for(int dec:{1,2})for(int m=0;m<5;++m){int best=-1,n=0;Mask bd=0;for(auto dead:pairs(d.hands[dec]|talon)){int v=optimized(c::contract(d,dec,c::rank(7,m),dead));n+=v>=7;if(v>best){best=v;bd=dead;}}
 check(best==optimized_uncached(c::contract(d,dec,c::rank(7,m),bd)),"max differential");std::cout<<"HIST ["<<dec<<","<<m<<","<<best<<","<<n<<","<<bd<<"]\n";}
 int compat=0,unresolved=0,legalprefix=0;
 for(auto dead:pairs(third|talon)){State root{c::contract(d,2,c::rank(7,3),dead)};auto s=root;bool legalok=true;
 for(auto x:{"SK","S7","SA"}){int k=card(x);if(!(legal(s.p)&bit(k))){legalok=false;break;}s=step(s,k);}
 if(!legalok)continue;++legalprefix;check(s.n==std::array<int,3>{0,0,1},"printed trick");
 std::vector<int> path;uint64_t nodes=0;bool found=witness(s,path,nodes);if(!found){unresolved+=nodes>100000;continue;}++compat;
 auto q=s;for(int x:path)q=step(q,x);check(q.n==std::array<int,3>{1,1,8},"source witness");
 std::cout<<"COMPAT {\"dead\":"<<dead<<",\"nodes\":"<<nodes<<",\"path\":";arr(path);std::cout<<"}\n";
 for(int x:leads(first)){auto l=step(root,x);int v=value(l);check(v==l.n[2]+optimized_uncached(l.p),"lead differential");
 auto lo=ddpath(l,false),hi=ddpath(l,true);
 std::cout<<"LEAD {\"dead\":"<<dead<<",\"card\":"<<x<<",\"dd\":"<<v<<",\"lo\":";arr(lo);std::cout<<",\"hi\":";arr(hi);std::cout<<"}\n";}
 }
 check(compat>0,"source compatible");std::cout<<"COMPATIBILITY ["<<legalprefix<<","<<compat<<","<<unresolved<<"]\n";
 for(int co=0;co<3;++co)for(int t:{6,7,8,9,10})for(int x=0;x<=10-t;++x){auto l=ledger(2,3,{x,10-t-x,t},co);
 std::cout<<"FINANCE ["<<co<<","<<t<<","<<x<<","<<l.whists[0][2]<<","<<l.mountain[0]<<","<<l.mountain[1]<<","<<score3(l,0,co)<<","<<score3(l,1,co)<<"]\n";}
 auto l=ledger(2,3,{1,1,8});auto k=ledger(2,3,{2,0,8});check(k.whists[0][2]-l.whists[0][2]==8,"direct eight-whist difference");
}
// E: first hand + exposed talon; sample second's initial ten, third
// discard via own-twelve strength. No actual hidden cards passed to policy.
// H1 assumes spade indication; H2 assumes actual red-suit indication,
// both deliberately uncalibrated. No claim these are auction posteriors.
bool accepts(Mask s,int m){
 if(!m)return true;
 if(m==1)return std::popcount(s&spades)>=4&&bool(s&hand({"SA","SQ","SJ"}));
 return std::popcount(s&hearts)>=4&&std::popcount(s&diamonds)>=2;
}
void leads_pilot(){
 auto cards=leads(first);std::cout<<"CARDS ";arr(cards);std::cout<<"\n";
 for(int m=0;m<3;++m){std::mt19937_64 rng(202612060187014ULL+m);std::vector<int> train(cards.size(),0);unsigned tries=0;
 for(int i=0;i<160;++i){Mask s;do{s=draw(~(first|talon),10,rng);check(++tries<2000000,"bounded hypothesis");}while(!accepts(s,m));
 auto d=make(talon,first,s);Mask dead=c::discard_bot(d.hands[2]|talon,c::rank(7,3),0);
 State root{c::contract(d,2,c::rank(7,3),dead)};
 std::vector<int> tricks,score,whists;
 for(int x:cards){auto q=step(root,x);auto n=ddpath(q,false);if(i==0)check(n[2]==q.n[2]+optimized_uncached(q.p),"sample DD check");
 auto l=ledger(2,3,n);tricks.push_back(n[2]);score.push_back(score3(l,0,2));whists.push_back(l.whists[0][2]);}
 if(i<32){for(size_t j=0;j<score.size();++j)train[j]+=score[j];}
 else{std::cout<<"DRAW {\"model\":"<<m<<",\"i\":"<<i-32<<",\"second\":"<<s<<",\"dead\":"<<dead<<",\"tricks\":";arr(tricks);std::cout<<",\"score3\":";arr(score);std::cout<<",\"whists\":";arr(whists);std::cout<<"}\n";}
 }
 size_t best=std::distance(train.begin(),std::max_element(train.begin(),train.end()));
 std::cout<<"PLAN {\"model\":"<<m<<",\"best\":"<<best<<",\"tries\":"<<tries<<",\"train_score3\":";arr(train);std::cout<<"}\n";
 }
}
// F: pre-auction conditional on second's ten only, fresh talon and
// first-hand partition. Force third 7C vs second red seven, with
// own-twelve-only strength selection/discard, fixed both whist,
// deterministic coalition DD paths. No opponent response probabilities.
void auction_pilot(){
 std::mt19937_64 rng(202612060188014ULL);
 for(int i=0;i<128;++i){Mask t=draw(~second,2,rng),f=draw(~(second|t),10,rng);auto d=make(t,f,second);
 Mask od=c::discard_bot(d.hands[2]|t,c::rank(7,3),0);
 Mask dd=c::discard_bot(second|t,c::rank(7,2),0),hd=c::discard_bot(second|t,c::rank(7,1),0);
 int mode=c::strength((second|t)&~dd,2)>c::strength((second|t)&~hd,1)?2:1;
 Mask dead=mode==2?dd:hd;
 auto p=ddpath(State{c::contract(d,2,c::rank(7,3),od)},false),q=ddpath(State{c::contract(d,1,c::rank(7,mode),dead)},false);
 auto lp=ledger(2,3,p),lq=ledger(1,mode,q);
 std::cout<<"AUCTION {\"i\":"<<i<<",\"talon\":"<<t<<",\"first\":"<<f<<",\"mode\":"<<mode<<",\"pass\":"<<score3(lp,1,2)<<",\"continue\":"<<score3(lq,1,2)<<",\"pass_tricks\":";arr(p);std::cout<<",\"continue_tricks\":";arr(q);std::cout<<"}\n";
 }
}
int main(){historical();leads_pilot();auction_pilot();std::cout<<"AK-B-014 VERIFIED\n";}
