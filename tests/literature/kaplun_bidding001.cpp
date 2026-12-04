#include "competitive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"card");return 8*a+b;}
Mask hand(std::initializer_list<const char*> a){Mask h=0;for(auto s:a){auto b=bit(card(s));check(!(h&b),"duplicate");h|=b;}return h;}
const Mask own=hand({"SA","SK","SQ","SJ","CA","CT","D9","HQ","HT","H9"});
const Mask ha=bit(8), diamonds=Mask(255)<<16;
const Mask good=hand({"ST","S9","S8","S7","HK","HJ","H8","H7","CK"});
const std::array<int,3> modes={2,1,4};
constexpr int train_n=4,test_n=4;
std::vector<Mask> pairs(Mask h){std::vector<Mask> v;for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1)v.push_back(bit(std::countr_zero(a))|bit(std::countr_zero(b)));return v;}
uint64_t comb(int n,int k){if(k<0||n<k||n<0)return 0;uint64_t x=1;for(int i=1;i<=k;++i)x=x*(n-i+1)/i;return x;}
uint64_t weight(Mask t,int cohort){if(!cohort)return comb(20,10);Mask left=~(own|t);if(!(left&ha))return 0;int d=std::popcount(left&diamonds);uint64_t w=0;for(int k=4;k<=d;++k)w+=comb(d,k)*comb(19-d,9-k);return w;}
TableDeal make(Mask t,Mask third){TableDeal d;d.leader=0;d.talon=t;d.hands={own,~(own|t|third),third};check(std::popcount(t)==2&&!(own&t)&&!(third&(own|t))&&std::popcount(third)==10&&std::popcount(d.hands[1])==10,"inventory");return d;}
Mask draw(Mask t,int cohort,std::mt19937_64& rng,std::set<Mask>& seen){std::vector<int> v;for(int i=0;i<32;++i)if(!(bit(i)&(t|own)))v.push_back(i);for(;;){std::shuffle(v.begin(),v.end(),rng);Mask h=0;for(int i=0;i<10;++i)h|=bit(v[i]);if(cohort&&(!(h&ha)||std::popcount(h&diamonds)<4))continue;if(seen.insert(h).second)return h;}}
int score3(const c::Ledger& l,int conv){return 10*((conv==2?2:1)*(2*l.pool[0]-l.pool[1]-l.pool[2])+l.mountain[1]+l.mountain[2]-2*l.mountain[0])+3*(l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0]);}
// Fixed single-whister scenarios. No actual pool closure or uncertain whist policy.
int value(int dec,int mode,int t,int conv){std::array<int,3> tr{};tr[dec]=t;int wh=dec==0?2:0;tr[wh]=10-t;return score3(c::settlement(dec,c::rank(6,mode),1u<<wh,tr,true,static_cast<c::Convention>(conv)),conv);}
struct Plan{int mode=2;Mask dead=0;int score=-1000000;};
std::array<Plan,3> select(Mask t,const std::vector<Mask>& training){
    std::array<Plan,3> best{};
    for(int m:modes)for(Mask dead:pairs(own|t)){
        std::array<int,3> sum{};
        for(Mask third:training){int tr=optimized(c::contract(make(t,third),0,c::rank(6,m),dead));for(int co=0;co<3;++co)sum[co]+=value(0,m,tr,co);}
        for(int co=0;co<3;++co)if(sum[co]>best[co].score)best[co]={m,dead,sum[co]};
    }return best;
}
void witness(const char* label,Mask t,Mask third,const std::array<int,3>& expected,bool assert_expected){
    auto d=make(t,third);std::cout<<"FIXTURE {\"label\":\""<<label<<"\",\"talon\":"<<t<<",\"third\":"<<third<<",\"maxima\":[";
    bool first=true;for(int i=0;i<3;++i){int m=modes[i],best=-1;Mask bd=0;for(Mask dead:pairs(own|t)){auto p=c::contract(d,0,c::rank(6,m),dead);int a=optimized(p),b=optimized_uncached(p);check(a==b,"cached/uncached mismatch");if(a>best){best=a;bd=dead;}}
        if(!first)std::cout<<",";first=false;std::cout<<"{\"mode\":"<<m<<",\"tricks\":"<<best<<",\"discard\":"<<bd<<"}";if(assert_expected)check(best==expected[i],"counterexample prediction mismatch");
    }std::cout<<"]}"<<std::endl;
}
int main(){
    check(std::popcount(own)==10&&std::popcount(good)==9&&!(own&good),"root inventory");
    auto a=c::replay_auction(0,{0,-1,1,1,2});check(a.turn==0&&a.high==2&&a.allowed(2)&&a.allowed(-1),"auction prefix");
    auto pass=a;pass.say(-1);check(pass.finished&&pass.owner==2,"pass branch");
    auto hold=a;hold.say(2);auto win=hold;win.say(-1);check(win.finished&&win.owner==0,"hold branch");check(hold.allowed(3),"overcall branch");auto over=hold;over.say(3);over.say(-1);check(over.finished&&over.owner==2,"overcall result");
    Mask ht=hand({"S7","D7"}),h3=hand({"S9","CK","CJ","C9","DA","DK","DQ","D8","HA","H8"});
    auto hd=make(ht,h3);check(hd.hands[1]==hand({"ST","S8","CQ","C8","C7","DJ","DT","HK","HJ","H7"}),"historical hand");
    int hist0=optimized(c::contract(hd,0,c::rank(6,4),hand({"D9","D7"}))),hist2=optimized(c::contract(hd,2,c::rank(6,2),hand({"S9","S7"})));
    check(hist0==6&&hist2==7,"historical predictions mismatch");
    std::cout<<"HISTORICAL {\"nt\":"<<hist0<<",\"diamond\":"<<hist2<<",\"conditional_single_whist_thirds\":[";
    for(int co=0;co<3;++co){if(co)std::cout<<",";std::cout<<"["<<value(0,4,hist0,co)<<","<<value(2,2,hist2,co)<<"]";}std::cout<<"]}"<<std::endl;
    witness("counterexample",hand({"H7","D7"}),hand({"CK","CJ","DA","DK","DQ","D8","HA","HK","HJ","H8"}),{2,5,5},true);
    auto talons=pairs(~own);check(talons.size()==231,"talon count");
    for(int co=0;co<2;++co){uint64_t population=0,useful=0;for(Mask t:talons){auto w=weight(t,co);population+=w;if(t&good)useful+=w;}
        std::cout<<"POPULATION {\"cohort\":"<<co<<",\"allocations\":"<<population<<",\"useful\":"<<useful<<"}"<<std::endl;
        std::mt19937_64 train_rng(202612040101ULL+co),test_rng(202612040201ULL+co);
        for(Mask t:talons){uint64_t w=weight(t,co);if(!w)continue;
            std::set<Mask> seen;std::vector<Mask> tr;for(int j=0;j<train_n;++j)tr.push_back(draw(t,co,train_rng,seen));
            // No evaluation deal is passed to the declarer's discard selector.
            auto plan=select(t,tr);
            std::cout<<"PLAN {\"cohort\":"<<co<<",\"talon\":"<<t<<",\"weight\":"<<w<<",\"training\":[";
            for(int j=0;j<train_n;++j){if(j)std::cout<<",";std::cout<<tr[j];}std::cout<<"],\"choices\":[";
            for(int conv=0;conv<3;++conv){if(conv)std::cout<<",";std::cout<<"["<<plan[conv].mode<<","<<plan[conv].dead<<","<<plan[conv].score<<"]";}std::cout<<"]}"<<std::endl;
            for(int j=0;j<test_n;++j){Mask third=draw(t,co,test_rng,seen);auto d=make(t,third);
                // Opponent discard uses only his twelve cards and fixed contract.
                auto dd=c::discard_bot(third|t,c::rank(6,2),0),dh=c::discard_bot(third|t,c::rank(6,1),0);
                int pd=optimized(c::contract(d,2,c::rank(6,2),dd)),ph=optimized(c::contract(d,2,c::rank(6,1),dh));
                // After hold, production opponent's legal action is pass or 6H.
                int response=c::bid_bot(hold,third);check(response==-1||response==3,"unexpected response");
                std::cout<<"TEST {\"cohort\":"<<co<<",\"talon\":"<<t<<",\"third\":"<<third<<",\"useful\":"<<(bool(t&good)?1:0)<<",\"response\":"<<response<<",\"pass_tricks\":"<<pd<<",\"overcall_tricks\":"<<ph<<",\"outcomes\":[";
                for(int conv=0;conv<3;++conv){if(conv)std::cout<<",";int m=plan[conv].mode;int t0=optimized(c::contract(d,0,c::rank(6,m),plan[conv].dead));
                    std::cout<<"["<<t0<<","<<value(0,m,t0,conv)<<","<<value(2,2,pd,conv)<<","<<value(2,1,ph,conv)<<"]";}
                std::cout<<"]}"<<std::endl;
            }
        }
        std::cerr<<"COHORT_DONE "<<co<<std::endl;
    }
}
