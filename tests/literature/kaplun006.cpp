#include "competitive.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){return int(8*std::string("SHDC").find(s[0])+std::string("AKQJT987").find(s[1]));}
std::string name(int c){return {"SHDC"[c/8],"AKQJT987"[c%8]};}
Mask hand(const char* s){Mask h=0;std::istringstream in(s);for(std::string c;in>>c;){check(!(h&bit(card(c))),"duplicate");h|=bit(card(c));}return h;}
Position root(){
    Position p;p.trump=1;p.declarer=2;p.leader=0;
    p.hand={hand("S9 S7 H9 H8 DK DQ DT D9 CJ CT"),hand("SK SQ S8 HK HJ DA CK CQ C9 C8"),hand("SA SJ ST HA HQ HT H7 D7 CA C7")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("DJ D8"),"discard");return p;
}
int go(Position& p,const char* c){auto [q,g]=play(p,card(c));p=q;return g;}
void verify(const Position& p,int taken,std::initializer_list<int> expected){
    auto a=evaluate(p),b=evaluate_uncached(p);
    check(a.size()==expected.size()&&a.size()==b.size(),"move count");
    unsigned i=0;for(int e:expected){check(a[i].card==b[i].card&&a[i].tricks==b[i].tricks&&taken+a[i].tricks==e,"move value");++i;}
}
int honors(Mask h){constexpr int a[]={4,3,2,1,0,0,0,0};int v=0;for(;h;h&=h-1)v+=a[std::countr_zero(h)%8];return v;}
int suitvalue(Mask h,int suit){h&=255u<<(8*suit);return std::popcount(h)+honors(h);}
struct Acc{
    double w=0,w2=0,sum[32]{},votes[32]{},fail[32]{};
    void add(const std::vector<Move>& a,double weight){
        int best=11;for(auto m:a)best=std::min(best,m.tricks);
        w+=weight;w2+=weight*weight;
        for(auto m:a){sum[m.card]+=weight*m.tricks;votes[m.card]+=weight*(m.tricks==best);fail[m.card]+=weight*(m.tricks<6);}
    }
    void report(Mask own,const char* label)const{
        std::cout<<label<<" weight="<<w<<" ESS="<<w*w/w2<<"\n";
        for(Mask m=own;m;m&=m-1){int c=std::countr_zero(m);std::cout<<name(c)<<" mean="<<sum[c]/w<<" votes="<<votes[c]/w<<" down="<<fail[c]/w<<"\n";}
    }
};
int main(int argc,char** argv){try{
    load_endgames_from_environment();std::cout<<std::setprecision(10);
    auto p=root();verify(p,0,{6,6,6,6,6,6,6,6,6,6});
    int taken=0;std::array<int,3> wins{};
    for(auto c:{"S9","SQ","SA","HA","H8","HJ","HQ","H9","HK","SK","SJ","S7","S8","ST","D9"}){
        taken+=go(p,c);if(p.table.empty())++wins[p.leader];
    }
    check(wins==std::array<int,3>{0,2,3}&&taken==3&&optimized(p)==3,"historical prefix");
    p=root();taken=0;for(auto c:{"CJ","CK","CA"})taken+=go(p,c);
    verify(p,taken,{5,6,6,5,5,5,5,6,6});
    for(auto c:{"SJ","S9","SK","SQ","SA","S7","HA","H9","HJ","HQ","H8","HK","S8","ST","DK","HT","DQ","DA","H7","DT","CQ","D7","D9","C9","CT","C8","C7"}){
        auto a=evaluate(p);int best=p.next()==p.declarer?-1:11;for(auto m:a)best=p.next()==p.declarer?std::max(best,m.tricks):std::min(best,m.tricks);
        bool ok=false;for(auto m:a)if(m.card==card(c)&&m.tricks==best)ok=true;
        check(ok,"nonoptimal winning-line move");taken+=go(p,c);
    }
    check(taken==6&&!legal(p),"winning line");
    p=root();Acc open;Mask unseen=~(p.hand[0]|p.hand[1]);
    for(Mask a=unseen;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        p.hand[2]=unseen&~(bit(std::countr_zero(a))|bit(std::countr_zero(b)));
        open.add(evaluate(p),1);
    }
    check(open.w==66&&open.sum[card("S9")]==317&&open.sum[card("CJ")]==318&&open.sum[card("DK")]==319,"open values");
    check(open.fail[card("CJ")]==51&&open.fail[card("S9")]==51,"open defeat counts");
    open.report(root().hand[0],"open-exact");
    std::cout<<"AK006 root, historical prefix, six-trick winning line, open enumeration passed\n";
    if(argc==1)return 0;
    InformationSet x;x.trump=1;x.observer=x.leader=0;x.declarer=2;x.remaining={10,10,10};x.own=root().hand[0];x.unseen=~x.own;
    Acc acc[7];for(unsigned seed=2026120600;seed<2026120604;++seed){std::mt19937_64 rng(seed);
        for(int i=0;i<512;++i){auto q=sample_reference(x,rng);auto v=evaluate(q);acc[0].add(v,1);
            int diff=suitvalue(q.hand[1],3)-suitvalue(q.hand[1],0);
            for(int j=0;j<3;++j){double scale=1<<j,w=1/(1+std::exp(-diff/scale));acc[1+2*j].add(v,w);acc[2+2*j].add(v,1-w);}
        }}
    for(int j=0;j<7;++j)acc[j].report(x.own,j==0?"uniform":std::string((j%2?"clubs":"spades")+std::to_string(1<<((j-1)/2))).c_str());
    x.observer=x.declarer=1;x.trump=3;x.own=root().hand[1];x.unseen=~x.own;
    std::array<int,11> hist{},besthist{};
    for(unsigned seed=2026120610;seed<2026120614;++seed){std::mt19937_64 rng(seed);
        for(int i=0;i<128;++i){auto q=sample_reference(x,rng);Mask kitty=~(q.hand[0]|q.hand[1]|q.hand[2]),h=q.hand[1]|kitty;
            q.hand[1]=h&~competitive::discard_bot(h,competitive::rank(6,3),seed);++hist[optimized(q)];
            if(i<4){int best=0;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){q.hand[1]=h&~(bit(std::countr_zero(a))|bit(std::countr_zero(b)));best=std::max(best,optimized(q));}++besthist[best];}
        }}
    std::cout<<"unwanted-contract histogram";for(int n:hist)std::cout<<" "<<n;
    std::cout<<"\nclairvoyant-discard histogram";for(int n:besthist)std::cout<<" "<<n;std::cout<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
