#include "competitive.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <stdexcept>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){return int(8*std::string("SHDC").find(s[0])+std::string("AKQJT987").find(s[1]));}
std::string name(int c){return {"SHDC"[c/8],"AKQJT987"[c%8]};}
Mask hand(const char* s){Mask h=0;std::istringstream in(s);for(std::string c;in>>c;){check(!(h&bit(card(c))),"duplicate");h|=bit(card(c));}return h;}
Position root(){Position p;p.trump=1;p.declarer=0;p.leader=0;p.hand={hand("SA HA HT H8 H7 DA DQ CK CQ CJ"),hand("S8 S7 HK HQ HJ DK DT D9 CA C8"),hand("SK SQ S9 H9 DJ D8 D7 CT C9 C7")};validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("SJ ST"),"discard");return p;}
int go(Position& p,const char* s){auto [q,g]=play(p,card(s));p=q;return g;}
Position critical(){auto p=root();int taken=0;for(auto c:{"HA","HJ","H9","H7","HQ","S9","HK","C7","H8"})taken+=go(p,c);check(taken==1&&p.next()==1&&p.table.empty(),"critical state");return p;}
int strength(Mask h){constexpr int a[]={4,3,2,1,0,0,0,0};int v=0;for(;h;h&=h-1)v+=a[std::countr_zero(h)%8];return v;}
double likelihood(Mask h,double scale){return 1/(1+std::exp((8-strength(h))/scale));}
struct Acc{
    double w=0,w2=0,spades=0,sum[32]{},votes[32]{},fail[32]{};
    void add(const std::vector<Move>& a,double weight,Mask partner){
        int best=11;for(auto m:a)best=std::min(best,m.tricks);
        w+=weight;w2+=weight*weight;spades+=weight*((partner&hand("SK SQ"))==hand("SK SQ"));
        for(auto m:a){sum[m.card]+=weight*(1+m.tricks);votes[m.card]+=weight*(m.tricks==best);fail[m.card]+=weight*(1+m.tricks<7);}
    }
    void report(const char* label,Mask own)const{
        std::cout<<label<<" weight="<<w<<" ESS="<<w*w/w2<<" KQ="<<spades/w<<"\n";
        for(Mask m=own;m;m&=m-1){int c=std::countr_zero(m);std::cout<<name(c)<<" mean="<<sum[c]/w<<" votes="<<votes[c]/w<<" defeated="<<fail[c]/w<<"\n";}
    }
};
int main(int argc,char** argv){try{
    load_endgames_from_environment();std::cout<<std::setprecision(10);
    auto p=root();for(auto m:evaluate(p))check(m.tricks==6,"root");
    auto q=critical();auto a=evaluate(q),b=evaluate_uncached(q);int expected[]={6,6,7,7,7,6,6};
    check(a.size()==7&&b.size()==7,"candidate count");
    for(int i=0;i<7;++i)check(a[i].card==b[i].card&&a[i].tricks==b[i].tricks&&1+a[i].tricks==expected[i],"critical value");
    int taken=0;std::array<int,3> winners{};
    for(auto c:{"HA","HJ","H9","H7","HQ","S9","HK","C7","H8","D9","DJ","DQ","CQ","CA","C9","S7","SK","SA"}){
        taken+=go(p,c);if(p.table.empty())++winners[p.leader];
    }
    check(winners==std::array<int,3>{3,3,0}&&taken==3&&optimized(p)==4,"historical concession");
    Mask played=hand("HA HJ H9 H7 HQ S9 HK C7 H8");
    InformationSet x;x.trump=1;x.leader=x.observer=1;x.declarer=0;x.own=q.hand[1];x.remaining={7,7,7};x.unseen=~(played|x.own);x.forbidden[2]=0xff00u;
    PreparedSampler sampler(x);check(sampler.world_count()==231660,"closed feasible support");
    // Open defence exposes partner, not declarer. Enumerate unknown discards.
    auto open=q;Mask unseen=~(q.hand[1]|q.hand[2]|played);Acc exposed;
    for(Mask m=unseen;m;m&=m-1)for(Mask k=m&(m-1);k;k&=k-1){
        open.hand[0]=unseen&~(bit(std::countr_zero(m))|bit(std::countr_zero(k)));
        validate(open);exposed.add(evaluate(open),1,open.hand[2]);
    }
    check(exposed.w==36&&exposed.sum[card("S8")]==174&&exposed.sum[card("D9")]==199,"open mean");
    check(exposed.votes[card("S8")]==33&&exposed.votes[card("D9")]==11&&exposed.fail[card("S8")]==36,"open votes");
    exposed.report("open-exact",x.own);
    // Verify scoring under the selected Leningrad rules; settlement projection
    // is not a full session closing algorithm.
    using namespace pref::competitive;
    auto made=settlement(0,rank(7,1),6,{7,3,0},true,Convention::Leningrad);
    check(made.pool[0]==4&&made.whists[1][0]==24&&made.mountain[2]==4,"individual whist liability");
    auto down=settlement(0,rank(7,1),2,{6,4,0},true,Convention::Leningrad);
    check(down.mountain[0]==8&&down.whists[1][0]==24&&down.whists[2][0]==24,"gentleman whist");
    // Three players, 10 whists per mountain point, doubled pool differential.
    auto projected=[](const Ledger& l,int i){
        int total=0,net=0;for(int j=0;j<3;++j){total+=l.mountain[j]-2*l.pool[j];net+=l.whists[i][j]-l.whists[j][i];}
        return 3*net+10*(total-3*(l.mountain[i]-2*l.pool[i])); // three times net whists
    };
    check(projected(down,1)==152&&projected(down,2)==152&&projected(down,0)==-304,"50 2/3 whists");
    std::cout<<"AK005 replay, all leads, open exact, individual whist and settlement projection passed\n";
    if(argc==1)return 0;
    Acc acc[3];auto start=std::chrono::steady_clock::now();
    for(unsigned seed=2026120500;seed<2026120504;++seed){std::mt19937_64 rng(seed);
        for(int i=0;i<512;++i){auto world=sample_reference(x,rng);auto v=evaluate(world);Mask partner=world.hand[2]|hand("H9 S9 C7");
            // Only 1 trump on partner is consistent with the first 3 tricks,
            // so the current bidder's additional trump-length bonus is zero.
            acc[0].add(v,1,partner);acc[1].add(v,likelihood(partner,2),partner);acc[2].add(v,likelihood(partner,1),partner);
        }
    }
    for(int i=0;i<3;++i)acc[i].report(i==0?"uniform":i==1?"whist-scale2":"whist-scale1",x.own);
    std::cout<<"elapsed_s="<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
