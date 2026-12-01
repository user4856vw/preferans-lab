#include "engine.hpp"
#include "packed_endgame.hpp"
#include "table_game.hpp"
#include "training.hpp"
#include <set>
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){
    check(s.size()==2,"bad card");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);
    check(a<4&&b<8,"bad card");return int(8*a+b);
}
Mask hand(const char* s){Mask h=0;std::istringstream in(s);for(std::string c;in>>c;){check(!(h&bit(card(c))),"duplicate");h|=bit(card(c));}return h;}
Position root(){
    Position p;p.trump=0;p.declarer=2;p.leader=0;
    p.hand={hand("SQ S8 S7 HK HQ HT DQ D9 CQ CT"),hand("S9 HJ H9 DT D8 D7 CA CK CJ C7"),hand("SA SK SJ ST HA H8 H7 DA DK DJ")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("C9 C8"),"discard");return p;
}
constexpr const char* history[]={"HK","H9","HA","SA","S7","S9","H7","HT","HJ","D7","DK","D9","H8","HQ","CA","CQ","C7","ST","DJ","DQ","D8","CT","CK","SJ","SK","S8","DT","DA","SQ","CJ"};
Position replay(Position p,unsigned n,int& taken,std::array<int,3>& wins){
    taken=0;wins={};for(unsigned i=0;i<n;++i){auto [q,g]=play(p,card(history[i]));p=q;taken+=g;if(p.table.empty())++wins[p.leader];}return p;
}
std::vector<int> prefix(unsigned n){
    std::vector<int> v;for(unsigned i=0;i<n;++i)v.push_back(card(history[i]));return v;
}
void verify_inference(const Position& p,int taken,
                      const std::array<std::array<int,11>,4>& hist){
    const Mask spades=hand("SA SK SQ SJ ST S9 S8 S7");
    const Mask hearts=hand("HA HK HQ HJ HT H9 H8 H7");
    const Mask dead=hand("C9 C8");
    const auto before=table_replay(root(),0,prefix(14));
    const auto after=table_replay(root(),0,prefix(15));
    check(before.p.next()==1 && before.p.table.size()==2,"before CA discard");
    check(!(before.forbidden[1]&(spades|hearts)),"premature void inference");
    check((after.forbidden[1]&(spades|hearts))==(spades|hearts),"CA must prove both voids");
    check(!(after.forbidden[0]&spades),"wrong seat excluded");
    const auto at5=training_information(root(),prefix(15),after.p.next());
    check(at5.forbidden==after.forbidden,"training/table inference at trick five");

    const auto r=table_replay(root(),0,prefix(18));
    const auto x=table_information(r,dead,false);
    const auto t=training_information(root(),prefix(18),p.next());
    check(x.observer==2 && x.own==p.hand[2] && x.unseen==(p.hand[0]|p.hand[1]),"declarer information boundary");
    check(x.forbidden==t.forbidden && x.own==t.own && x.unseen==t.unseen &&
          x.remaining==t.remaining && x.table==t.table,"production information paths differ");
    check((x.forbidden[1]&(spades|hearts))==(spades|hearts),"voids lost after next trick");
    PreparedSampler sampler(x), training_sampler(t);
    check(sampler.world_count()==15 && training_sampler.world_count()==15,"production feasible world count");
    // Controlled ablation: same public position and hand sizes; remove ONLY
    // the compulsory-trump deduction. Heart void and other facts stay fixed.
    auto ablated=x;ablated.forbidden[1]&=~spades;
    PreparedSampler unrestricted(ablated);
    check(unrestricted.world_count()==70,"ablation world count");
    unsigned impossible=0;
    for(std::uint64_t i=0;i<unrestricted.world_count();++i)
        impossible+=bool(unrestricted.at(i).hand[1]&spades);
    check(impossible==55,"ablation must admit 55 impossible worlds");
    std::set<std::array<Mask,seats>> actual,expected;
    for(Mask h=x.unseen;;h=(h-1)&x.unseen){
        if(std::popcount(h)==4 && !((x.unseen^h)&spades))
            expected.insert({h,x.unseen^h,x.own});
        if(!h)break;
    }
    for(std::uint64_t i=0;i<sampler.world_count();++i){
        auto q=sampler.at(i);
        check(!(q.hand[1]&(spades|hearts)),"impossible production world");
        check(actual.insert(q.hand).second,"duplicate world");
        check(q.hand==training_sampler.at(i).hand,"production samplers differ");
    }
    check(actual==expected && actual.count(p.hand)==1,"production support differs from independent enumeration");
    std::mt19937_64 rng(2026120107);
    for(unsigned i=0;i<256;++i){
        check(actual.count(sampler.draw(rng).hand)==1,"prepared random draw violates support");
        check(actual.count(sample_reference(x,rng).hand)==1,"reference random draw violates support");
    }
    // Exercise the real exact-estimation path, not a separately hand-filtered loop.
    for(const auto& info:{x,t}){
        const auto v=world_estimates(info,15,2026120107,taken,true);
        check(v.exact&&v.worlds==15&&v.estimates.size()==4,"production exact estimation");
        const char* candidates[]={"SK","SJ","DA","DJ"};
        for(unsigned i=0;i<4;++i){
            check(v.estimates[i].card==card(candidates[i]),"production candidate order");
            for(unsigned k=0;k<11;++k)
                check(v.estimates[i].histogram[k]==unsigned(hist[i][k]),"production histogram differs");
        }
    }
    std::cout<<"AK007 production void inference: 70 -> 15 worlds; 55 impossible eliminated; table/training/reference/exact support passed\n";
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();
    int taken;std::array<int,3> wins;
    auto end=replay(root(),30,taken,wins);check(wins==std::array<int,3>{3,1,6}&&taken==6&&!legal(end),"historical replay");
    auto p=replay(root(),18,taken,wins);check(taken==4&&p.next()==2&&p.table.empty(),"critical position");
    auto a=evaluate(p);int expected[]={7,6,7,6};
    check(a.size()==4,"candidate count");for(unsigned i=0;i<4;++i)check(a[i].tricks+taken==expected[i],"actual values");
    Mask u=p.hand[0]|p.hand[1];unsigned n=0;
    std::array<std::array<int,11>,4> hist{};
    std::array<int,4> lengths{};
    for(Mask h=u;;h=(h-1)&u){
        if(std::popcount(h)==4&&((u^h)&255u)==0){
            auto original=root();original.hand[0]=(original.hand[0]^p.hand[0])|h;original.hand[1]=(original.hand[1]^p.hand[1])|(u^h);
            validate(original);int g;std::array<int,3> w;
            auto q=replay(original,18,g,w);check(q.hand[0]==h&&q.hand[1]==(u^h)&&g==4,"world history");
            auto x=evaluate(q),y=evaluate_uncached(q);check(x.size()==4&&y.size()==4,"world move count");
            for(unsigned i=0;i<4;++i){auto [z,k]=play(q,x[i].card);check(x[i].card==y[i].card&&x[i].tricks==y[i].tricks&&x[i].tricks==k+exhaustive(z),"independent exhaustive mismatch");++hist[i][g+x[i].tricks];}
            ++lengths[1+std::popcount(h&(255u<<16))];++n;
        }if(!h)break;
    }
    check(n==15&&lengths==std::array<int,4>{0,3,9,3},"feasible support");
    check(hist[0][7]==15&&hist[1][5]==3&&hist[1][6]==11&&hist[1][7]==1&&hist[2][6]==3&&hist[2][7]==12&&hist[3][6]==12&&hist[3][7]==3,"world histogram");
    verify_inference(p,taken,hist);
    std::cout<<"AK007 replay and 60 exact candidate values passed; 15 worlds, DD successes SK/SJ/DA/DJ=15/1/12/3\n";
    if(argc>1){std::vector<double> times;for(int i=0;i<101;++i){reset_solver_metrics(true);auto t=std::chrono::steady_clock::now();auto v=evaluate(p);times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count());check(v.size()==4,"timing");for(unsigned j=0;j<4;++j)check(v[j].tricks+4==expected[j],"timed value");}std::sort(times.begin(),times.end());std::cout<<"median_ms="<<times[50]<<" p95_ms="<<times[95]<<"\n";}
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
