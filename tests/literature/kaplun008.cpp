#include "table_game.hpp"
#include "training.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace pref;
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
int card(std::string s){auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(s.size()==2&&a<4&&b<8,"bad card");return int(a*8+b);}
Mask hand(const char* s){Mask h=0;std::istringstream in(s);for(std::string c;in>>c;){check(!(h&bit(card(c))),"duplicate");h|=bit(card(c));}return h;}
std::vector<int> seq(const char* s){std::vector<int> v;std::istringstream in(s);for(std::string c;in>>c;)v.push_back(card(c));return v;}
Position root(){Position p;p.trump=3;p.declarer=2;p.leader=0;
    p.hand={hand("ST SJ SQ CJ CQ D8 H8 H9 HJ HA"),hand("S7 S9 SK C9 CK D7 D9 DQ DA H7"),hand("SA C7 C8 CT CA DT DK HT HQ HK")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("S8 DJ"),"discard");return p;}
const auto prefix=seq("SQ S7 SA HK HA H7 D8 DA DT");
int value(Position p,int c,int taken){auto [q,g]=play(p,c);int a=optimized(q),b=optimized_uncached(q);check(a==b,"cached/uncached mismatch");return taken+g+a;}
int main(int argc,char** argv){try{
    load_endgames_from_environment();auto p=root();auto r=table_replay(p,0,prefix);check(r.tricks==std::array<int,3>{1,1,1}&&r.p.next()==1&&r.p.table.empty(),"critical prefix");
    const auto recorded=seq("SQ S7 SA HK HA H7 D8 DA DT SK C8 SJ CA CQ C9 DK CJ D7 ST S9 C7 HT HJ CK DQ");
    auto hist=table_replay(p,0,recorded);check(hist.tricks==std::array<int,3>{2,2,4}&&hist.p.table==seq("DQ"),"recorded prefix");
    // Source stops by agreement at trick nine; this is one legal completion, not a recorded history.
    auto finish=recorded;for(int c:seq("CT H8 HQ H9 D9"))finish.push_back(c);
    auto end=table_replay(p,0,finish);check(end.tricks==std::array<int,3>{2,2,6}&&!legal(end.p),"agreed completion");
    auto a=evaluate(r.p);check(a.size()==7,"legal leads");
    for(auto m:a){int expected=m.card/8==2?5:6;check(m.tricks+1==expected&&value(r.p,m.card,1)==expected,"fourth lead value");}
    for(const char* line:{"D7 DK CQ H8 C9 HQ D9","D9 DK CQ H8 C9 HQ D7","DQ DK CQ H8 C9 HQ D9"}){
        auto path=prefix;for(int c:seq(line))path.push_back(c);auto q=table_replay(p,0,path);
        auto v=evaluate(q.p);check(v.size()==4&&q.p.next()==2,"repeat diamond position");
        for(auto m:v)check(q.tricks[2]+m.tricks==(m.card==card("CA")?5:4),"overtrump values");
    }
    auto x=table_information(r,hand("S8 DJ"),false);PreparedSampler sampler(x);
    check(sampler.world_count()==411840,"closed support");
    check(x.forbidden==std::array<Mask,3>{},"no voids yet");
    auto opened=x;opened.forbidden[0]=~r.p.hand[0];PreparedSampler open(opened);
    check(open.world_count()==36,"open support with unknown dead");
    std::array<std::array<unsigned,11>,32> h{};
    auto ex=world_estimates(opened,36,2026120108,1,true);check(ex.exact&&ex.worlds==36,"exact open metadata");
    for(auto m:ex.estimates)h[m.card]=m.histogram;
    auto verify=[&](const char* c,std::array<unsigned,11> expected){check(h[card(c)]==expected,"open histogram");};
    for(auto c:{"SK","S9"})verify(c,{0,0,0,10,16,3,7});
    for(auto c:{"DQ","D9","D7"})verify(c,{0,0,5,5,22,4});
    verify("CK",{0,0,0,3,7,17,9});verify("C9",{0,0,0,6,9,13,8});
    // Enumerate declarer's remaining seven of sixteen cards. Every choice
    // has 36 possible first-hand/dead allocations; no previous show-outs.
    unsigned all=0,hearts=0,contra=0,contra4=0;
    for(Mask v=x.unseen;;v=(v-1)&x.unseen){
        if(std::popcount(v)==7){Mask initial=v|hand("SA HK DT");int H=std::popcount(initial&(255u<<8)),D=std::popcount(initial&(255u<<16)),C=std::popcount(initial&(255u<<24));
            all+=36;if(H>=3){hearts+=36;if(D>2){contra+=36;if(C>=4)contra4+=36;}}}
        if(!v)break;
    }
    check(all==411840&&hearts==316800&&contra==44856&&!contra4,"soft inference counterexample counts");
    // Explicit legal 6C holding with 3 hearts, 3 diamonds, 3 clubs and SA.
    auto witness=p;witness.hand[2]=hand("SA HK HQ HJ DK DJ DT CA CQ CJ");
    Mask left=~(witness.hand[1]|witness.hand[2]);Mask keep=hand("SQ HA D8");check((left&keep)==keep,"witness prefix");
    witness.hand[0]=keep;for(Mask v=left&~keep;std::popcount(witness.hand[0])<10;v&=v-1)witness.hand[0]|=bit(std::countr_zero(v));
    validate(witness);auto w=table_replay(witness,0,prefix);check(w.p.next()==1,"witness legal replay");
    std::cout<<"AK008 replay, seven tactical leads, three overtrump branches, 36 exact open worlds and 411840 closed worlds passed\n";
    if(argc>1){
        // Diagnostic uniform closed-card model, not calibrated auction evidence.
        auto z=world_estimates(x,2048,2026120108,1,false);
        for(auto m:z.estimates)std::cout<<"card="<<m.card<<" mean="<<m.mean<<" votes="<<m.votes<<" down="<<std::accumulate(m.histogram.begin(),m.histogram.begin()+6,0u)<<" / "<<z.worlds<<"\n";
        auto opening=evaluate(p);for(auto m:opening)std::cout<<"opening="<<m.card<<" DD="<<m.tricks<<"\n";
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
